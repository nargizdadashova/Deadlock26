/*
 * tampon.c - Sinirli (bounded) tampon modulunun gerceklemesi
 * Arayuz icin bkz. tampon.h
 *
 * SINIF: Tampon
 *   Ureticilerle tuketiciler arasindaki ortak bellek alanidir. Ayni anda tek
 *   is parcacigi icine girebilir (mutex). Doluyken ekleyen, bosken alan
 *   is parcacigi kosul degiskeninde (pthread_cond_t) uyur; karsi taraf bir
 *   islem yapinca uyandirilir. Bu, Lab07'deki Java monitor yapisinin
 *   (synchronized + wait/notifyAll) C/pthread karsiligidir.
 */

#include <stdlib.h>   /* malloc, free */
#include <string.h>   /* strncpy */
#include "tampon.h"
#include "common/utils.h"

#define KAPAT_MAX_TAMPON 32   /* tampon_kapat_hepsi'nin isleyebilecegi en fazla tampon */

/* ------------------------------------------------------------------ */
/* Yardimcilar: kilit islemleri, loglar ve izleme kancalari TEK yerde   */
/* ------------------------------------------------------------------ */

/* Tamponla ilgili bir senkronizasyon olayini loglar (kilit aldi/birakti, bekliyor...).
 * 'format' icindeki %s tampon adiyla doldurulur. */
static void olay_logla(const Tampon *t, const char *kimlik, const char *format)
{
    if (t->logger != NULL) {
        logger_log(t->logger, kimlik, format, t->ad);
    }
}

/* Tamponun kilidini alir (gerekirse bekler). Izleme: "kilit bekliyor" ->
 * "kilidi tutuyor". Basarili olunca "kilidini aldi" logu yazar.
 * Log, kilit ELDEYKEN yazilir: boylece loglardaki sira gercek sirayla ayni olur. */
static void kilit_al(Tampon *t, const char *kimlik)
{
    deadlock_wait_begin(t->izleyici, WAIT_LOCK, t->kaynak_no);
    pthread_mutex_lock(&t->kilit);
    deadlock_wait_end(t->izleyici);
    deadlock_lock_acquired(t->izleyici, t->kaynak_no);
    olay_logla(t, kimlik, "%s kilidini aldi");
}

/* "kilidini birakti" logunu yazar, SONRA kilidi birakir. */
static void kilit_birak(Tampon *t, const char *kimlik)
{
    olay_logla(t, kimlik, "%s kilidini birakti");
    deadlock_lock_released(t->izleyici, t->kaynak_no);
    pthread_mutex_unlock(&t->kilit);
}

/* cond_wait'e girmeden hemen once: cond_wait kilidi BIRAKIR, izleyiciye bildir. */
static void bekleme_basla(Tampon *t, WaitType tip)
{
    deadlock_lock_released(t->izleyici, t->kaynak_no);
    deadlock_wait_begin(t->izleyici, tip, t->kaynak_no);
}

/* cond_wait'ten donunce: kilit GERI ALINMISTIR, izleyiciye bildir. */
static void bekleme_bitir(Tampon *t)
{
    deadlock_wait_end(t->izleyici);
    deadlock_lock_acquired(t->izleyici, t->kaynak_no);
}

/* Ekleme islemi; kilit ZATEN elde olmalidir. */
static int ekle_icerik(Tampon *t, int deger, const char *kimlik)
{
    /* Tampon doluysa bekle. "if" degil "while" kullaniyoruz: uyandiginda
     * durumu tekrar kontrol etmeliyiz (sahte uyanma / baska uretici yeri
     * kapmis olabilir). Bkz. Lab07 kubDelik: while (available) wait(); */
    while (t->adet == t->kapasite && !t->kapali) {
        olay_logla(t, kimlik, "%s dolu, bekliyor (kilit birakilacak)");
        bekleme_basla(t, WAIT_FULL);
        /* cond_wait: kilidi BIRAKIR + uyur; uyanirken kilidi GERI ALIR */
        pthread_cond_wait(&t->bos_yer_var, &t->kilit);
        bekleme_bitir(t);
        olay_logla(t, kimlik, "%s icin uyandi (kilit geri alindi)");
    }

    /* Beklerken tampon kapatildiysa eleman eklemeden cik */
    if (t->kapali) {
        return TAMPON_KAPALI;
    }

    /* Elemani "son" konumuna yaz, indeksi dairesel olarak ilerlet */
    t->veri[t->son] = deger;
    t->giris_zamani[t->son] = simdi_ms();          /* tamponda ne kadar kaldigini olcmek icin */
    t->son = (t->son + 1) % t->kapasite;
    t->adet++;
    t->eklenen++;

    /* Bekleyen bir tuketiciye "tamponda veri var" haberi ver */
    pthread_cond_signal(&t->dolu_yer_var);
    return TAMPON_TAMAM;
}

/* Cikarma islemi; kilit ZATEN elde olmalidir. */
static int cikar_icerik(Tampon *t, int *deger, const char *kimlik)
{
    /* Tampon bossa bekle (ekle_icerik'in ayna goruntusu) */
    while (t->adet == 0 && !t->kapali) {
        olay_logla(t, kimlik, "%s bos, bekliyor (kilit birakilacak)");
        bekleme_basla(t, WAIT_EMPTY);
        pthread_cond_wait(&t->dolu_yer_var, &t->kilit);
        bekleme_bitir(t);
        olay_logla(t, kimlik, "%s icin uyandi (kilit geri alindi)");
    }

    /* Kapali ve bos: artik gelecek veri yok, tuketici donguden cikabilir.
     * Kapali ama icinde veri varsa kalan veriler tuketilmeye devam eder. */
    if (t->adet == 0) {
        return TAMPON_KAPALI;
    }

    /* En eski elemani "bas" konumundan oku, indeksi dairesel ilerlet */
    *deger = t->veri[t->bas];
    t->toplam_bekleme_ms += simdi_ms() - t->giris_zamani[t->bas];  /* tamponda gecen sure */
    t->bas = (t->bas + 1) % t->kapasite;
    t->adet--;
    t->cikarilan++;

    /* Bekleyen bir uretici varsa "yer acildi" haberi ver */
    pthread_cond_signal(&t->bos_yer_var);
    return TAMPON_TAMAM;
}

/* ------------------------------------------------------------------ */
/* Genel arayuz                                                        */
/* ------------------------------------------------------------------ */

/*
 * tampon_baslat: Tampon nesnesini kullanima hazirlar ("kurucu" / constructor).
 *   t        : hazirlanacak Tampon (cagiran taraf bellegini ayirmis olmali)
 *   ad       : tampon adi ("A", "B" ...)
 *   kapasite : en fazla kac eleman tutabilecegi (>= 1 olmali)
 *   logger   : senkronizasyon loglari icin (NULL olabilir)
 * Donus: TAMPON_TAMAM veya TAMPON_HATA
 */
int tampon_baslat(Tampon *t, const char *ad, int kapasite, Logger *logger)
{
    /* 1) Parametre kontrolu: gecersiz girdiyle calismaya devam etmeyiz */
    if (t == NULL || ad == NULL || kapasite < 1) {
        return TAMPON_HATA;
    }

    /* 2) Tampon adini guvenle kopyala (tasma olmasin diye uzunluk sinirli) */
    strncpy(t->ad, ad, TAMPON_AD_UZUNLUK - 1);
    t->ad[TAMPON_AD_UZUNLUK - 1] = '\0';   /* strncpy sonlandirmayi garanti etmez */

    /* 3) Dairesel kuyrugun veri dizisini malloc ile ayir */
    t->veri = (int *)malloc(sizeof(int) * (size_t)kapasite);
    if (t->veri == NULL) {
        return TAMPON_HATA;                /* bellek yetersiz */
    }
    t->giris_zamani = (long long *)malloc(sizeof(long long) * (size_t)kapasite);
    if (t->giris_zamani == NULL) {
        free(t->veri);
        return TAMPON_HATA;
    }

    /* 4) Baslangic degerleri: tampon bos */
    t->kapasite    = kapasite;
    t->bas         = 0;
    t->son         = 0;
    t->adet        = 0;
    t->eklenen     = 0;
    t->cikarilan   = 0;
    t->toplam_bekleme_ms = 0;
    atomic_store(&t->kapali, 0);
    t->logger      = logger;
    t->izleyici    = NULL;                 /* izleme sonradan baglanir */
    t->kaynak_no   = -1;

    /* 5) Senkronizasyon nesnelerini baslat.
     *    pthread_* fonksiyonlari basarida 0 doner. Biri basarisiz olursa
     *    o ana kadar aldigimiz kaynaklari geri verip hata donmeliyiz. */
    if (pthread_mutex_init(&t->kilit, NULL) != 0) {
        free(t->veri);
        free(t->giris_zamani);
        return TAMPON_HATA;
    }
    if (pthread_cond_init(&t->bos_yer_var, NULL) != 0) {
        pthread_mutex_destroy(&t->kilit);
        free(t->veri);
        free(t->giris_zamani);
        return TAMPON_HATA;
    }
    if (pthread_cond_init(&t->dolu_yer_var, NULL) != 0) {
        pthread_cond_destroy(&t->bos_yer_var);
        pthread_mutex_destroy(&t->kilit);
        free(t->veri);
        free(t->giris_zamani);
        return TAMPON_HATA;
    }

    return TAMPON_TAMAM;
}

/* tampon_izleyici_bagla: Tamponu kilitlenme izleyicisine tanitir. Bundan sonra
 * kilit/bekleme olaylari izleyicinin durum tablosuna bildirilir. */
void tampon_izleyici_bagla(Tampon *t, DeadlockMonitor *izleyici, int kaynak_no)
{
    if (t != NULL) {
        t->izleyici  = izleyici;
        t->kaynak_no = kaynak_no;
    }
}

/*
 * tampon_ekle: Tampona bir eleman ekler (ureticiler cagirir).
 * Tampon doluysa yer acilana kadar BEKLER.
 * Donus: TAMPON_TAMAM, tampon kapatilmissa TAMPON_KAPALI
 */
int tampon_ekle(Tampon *t, int deger, const char *kimlik)
{
    int sonuc;

    if (t == NULL) {
        return TAMPON_HATA;
    }
    if (kimlik == NULL) {
        kimlik = "?";
    }

    /* KRITIK BOLGE BASLANGICI: ayni anda tek is parcacigi girebilir */
    kilit_al(t, kimlik);
    sonuc = ekle_icerik(t, deger, kimlik);
    kilit_birak(t, kimlik);
    /* KRITIK BOLGE SONU */
    return sonuc;
}

/*
 * tampon_cikar: Tampondan en eski elemani alir ve tampondan SILER
 * (tuketiciler cagirir). Tampon bossa veri gelene kadar BEKLER.
 * Eleman *deger'e yazilir.
 * Donus: TAMPON_TAMAM; tampon kapali VE bos ise TAMPON_KAPALI
 */
int tampon_cikar(Tampon *t, int *deger, const char *kimlik)
{
    int sonuc;

    if (t == NULL || deger == NULL) {
        return TAMPON_HATA;
    }
    if (kimlik == NULL) {
        kimlik = "?";
    }

    kilit_al(t, kimlik);                    /* kritik bolge basi */
    sonuc = cikar_icerik(t, deger, kimlik);
    kilit_birak(t, kimlik);                 /* kritik bolge sonu */
    return sonuc;
}

/*
 * tampon_kilitle: Kilidi "yoklayarak" almaya calisir: dener, alamazsa 1 ms uyuyup tekrar dener.
 * Neden normal pthread_mutex_lock degil? Iki kilit tutan tuketiciler kilitlenince
 * (Deney 3) bu bekleme hic bitmez. pthread_mutex_lock bir kez beklemeye basladi mi
 * geri donulemez ve program sure dolunca kapanamazdi. Yoklama sayesinde tampon
 * kapatildiginda bekleyen is parcacigi vazgecip sonlanabilir.
 */
int tampon_kilitle(Tampon *t, const char *kimlik)
{
    if (t == NULL) {
        return TAMPON_HATA;
    }
    if (kimlik == NULL) {
        kimlik = "?";
    }

    deadlock_wait_begin(t->izleyici, WAIT_LOCK, t->kaynak_no);
    while (pthread_mutex_trylock(&t->kilit) != 0) {
        if (t->kapali) {                                  /* program bitiyor */
            deadlock_wait_end(t->izleyici);
            return TAMPON_KAPALI;
        }
        bekle_ms(1);
    }
    deadlock_wait_end(t->izleyici);
    deadlock_lock_acquired(t->izleyici, t->kaynak_no);
    olay_logla(t, kimlik, "%s kilidini aldi");
    return TAMPON_TAMAM;
}

/* tampon_kilit_birak: tampon_kilitle ile alinan kilidi birakir. */
void tampon_kilit_birak(Tampon *t, const char *kimlik)
{
    if (t != NULL) {
        kilit_birak(t, kimlik != NULL ? kimlik : "?");
    }
}

/* tampon_ekle_kilitli: Kilit ZATEN elde iken eleman ekler (iki kilit tutan tuketici icin).
 * Tampon doluysa yine bekler; cond_wait bu tamponun kilidini gecici olarak birakir. */
int tampon_ekle_kilitli(Tampon *t, int deger, const char *kimlik)
{
    if (t == NULL) {
        return TAMPON_HATA;
    }
    return ekle_icerik(t, deger, kimlik != NULL ? kimlik : "?");
}

/*
 * tampon_kapat_hepsi: Tamponlari kapatir ve bekleyen tum is parcaciklarini uyandirir.
 * Program suresi dolunca sistem modulu cagirir.
 *
 * Neden turlu deneme? Bir tamponun kilidi, BASKA bir tamponun kapanmasini
 * bekleyen bir is parcacigi tarafindan tutuluyor olabilir (iki kilit tutan
 * tuketici). Tamponlari sirayla bloke olarak kapatsaydik, kendimiz kilitlenirdik.
 *  1) Once hepsinin "kapali" bayragi KILITSIZ (atomik) olarak kurulur.
 *  2) Sonra hepsi turlu denenir: kilit alinabilirse uyandirma kilit ALTINDA
 *     yapilir (kacirilmis uyandirma olmaz); alinamazsa kilitsiz uyandirma
 *     yapilip bir sonraki turda tekrar denenir.
 */
void tampon_kapat_hepsi(Tampon *tamponlar, int adet)
{
    char bitti[KAPAT_MAX_TAMPON] = {0};
    int  kalan, i;

    if (tamponlar == NULL || adet <= 0) {
        return;
    }
    if (adet > KAPAT_MAX_TAMPON) {
        adet = KAPAT_MAX_TAMPON;
    }

    for (i = 0; i < adet; i++) {
        atomic_store(&tamponlar[i].kapali, 1);
    }

    kalan = adet;
    while (kalan > 0) {
        for (i = 0; i < adet; i++) {
            Tampon *t = &tamponlar[i];

            if (bitti[i]) {
                continue;
            }
            pthread_cond_broadcast(&t->bos_yer_var);
            pthread_cond_broadcast(&t->dolu_yer_var);
            if (pthread_mutex_trylock(&t->kilit) == 0) {
                pthread_cond_broadcast(&t->bos_yer_var);
                pthread_cond_broadcast(&t->dolu_yer_var);
                pthread_mutex_unlock(&t->kilit);
                bitti[i] = 1;
                kalan--;
            }
        }
        if (kalan > 0) {
            bekle_ms(1);
        }
    }
}

/* tampon_adet: O anki eleman sayisini doner (izleyici/loglama icin).
 * Bu fonksiyon kilit olaylarini LOGLAMAZ ve izleme kancalarini kullanmaz
 * (sadece okuma amacli, cok sik cagrilir). */
int tampon_adet(Tampon *t)
{
    int sonuc;

    if (t == NULL) {
        return TAMPON_HATA;
    }
    pthread_mutex_lock(&t->kilit);          /* okurken bile kilit: tutarli deger */
    sonuc = t->adet;
    pthread_mutex_unlock(&t->kilit);
    return sonuc;
}

/*
 * tampon_yoket: Kaynaklari serbest birakir ("yikici" / destructor).
 * DIKKAT: Cagirmadan once tum is parcaciklari bitmis (pthread_join) olmalidir.
 */
void tampon_yoket(Tampon *t)
{
    if (t == NULL) {
        return;
    }
    pthread_cond_destroy(&t->dolu_yer_var);
    pthread_cond_destroy(&t->bos_yer_var);
    pthread_mutex_destroy(&t->kilit);
    free(t->veri);
    free(t->giris_zamani);
    t->veri = NULL;                         /* ikinci kez free'yi onler */
    t->giris_zamani = NULL;
}
