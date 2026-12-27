/*
 * tampon.h - Sinirli (bounded) tampon modulu
 *
 * Uretici ve tuketici is parcaciklari arasinda veri aktarimini saglar.
 * Tampon, sabit kapasiteli dairesel bir kuyruktur (FIFO).
 *
 * Nesne yonelimli kullanim kurali:
 *   - Tampon struct'i "sinif", tampon_* fonksiyonlari "metot" gibidir.
 *   - Her metodun ilk parametresi nesnenin kendisidir (Java'daki "this").
 *   - Struct alanlarina disaridan DOGRUDAN erismeyin, fonksiyonlari kullanin.
 *
 * Ornek kullanim:
 *   Tampon a;
 *   tampon_baslat(&a, "A", 22, &logger);
 *   tampon_ekle(&a, 42, "P1");          // dolu ise bekler
 *   int x; tampon_cikar(&a, &x, "C1");  // bos ise bekler
 *   tampon_yoket(&a);
 */

#ifndef TAMPON_H
#define TAMPON_H

#include <pthread.h>
#include <stdatomic.h>
#include "common/logger.h"
#include "deadlock.h"

#define TAMPON_AD_UZUNLUK 16   /* "A", "B" gibi kisa tampon adlari icin */

/* Tampon islemlerinin donus kodlari */
#define TAMPON_TAMAM   0       /* islem basarili */
#define TAMPON_KAPALI -1       /* tampon kapatildi, islem yapilamaz */
#define TAMPON_HATA   -2       /* gecersiz parametre, bellek hatasi vb. */

typedef struct {
    /* --- Kimlik --- */
    char ad[TAMPON_AD_UZUNLUK];  /* tampon adi: "A", "B" ... (loglarda gorunur) */

    /* --- Dairesel kuyruk verisi --- */
    int *veri;                   /* tamsayilari tutan dizi (malloc ile ayrilir) */
    int  kapasite;               /* en fazla kac eleman tutabilir */
    int  bas;                    /* bir sonraki CIKARILACAK elemanin indeksi */
    int  son;                    /* bir sonraki EKLENECEK elemanin indeksi */
    int  adet;                   /* su an icerideki eleman sayisi */

    /* --- Istatistikler (kilit altinda guncellenir; is parcaciklari bittikten sonra okunur) --- */
    long long *giris_zamani;     /* her elemanin tampona girdigi an (ms); veri[] ile ayni indeks */
    long       eklenen;          /* toplam eklenen eleman sayisi */
    long       cikarilan;        /* toplam cikarilan eleman sayisi */
    long long  toplam_bekleme_ms;/* elemanlarin tamponda gecirdigi toplam sure */

    /* --- Senkronizasyon --- */
    pthread_mutex_t kilit;       /* karsilikli dislama: kritik bolgeyi korur */
    pthread_cond_t  bos_yer_var; /* "tamponda yer acildi" - dolu iken uretici bekler */
    pthread_cond_t  dolu_yer_var;/* "tampona veri geldi" - bos iken tuketici bekler */

    /* --- Kapanis --- */
    atomic_int kapali;           /* 1 ise program bitiyor. Atomik: kilit alinmadan
                                  * da guvenle okunabilsin (kilitlenme aninda gerekli) */

    /* --- Senkronizasyon loglamasi ("P1 A kilidini aldi/birakti") --- */
    Logger *logger;              /* NULL ise hicbir sey loglanmaz */

    /* --- Kilitlenme izleme --- */
    DeadlockMonitor *izleyici;   /* NULL ise izleme yok */
    int              kaynak_no;  /* izleyicideki kaynak indeksi */
} Tampon;

/* Tamponu hazirlar. Basarili ise TAMPON_TAMAM, degilse TAMPON_HATA doner.
 * Kilit alma/birakma ve bekleme olaylari logger'a yazilir (logger NULL olabilir). */
int  tampon_baslat(Tampon *t, const char *ad, int kapasite, Logger *logger);

/* Tamponu kilitlenme izleyicisine baglar (kaynak_no: izleyicideki indeks). */
void tampon_izleyici_bagla(Tampon *t, DeadlockMonitor *izleyici, int kaynak_no);

/* Tampon doluysa bekler, sonra deger'i ekler.
 * kimlik: cagiran is parcacigi adi ("P1"); loglarda gorunur.
 * Tampon kapatilmissa TAMPON_KAPALI doner. */
int  tampon_ekle(Tampon *t, int deger, const char *kimlik);

/* Tampon bossa bekler, sonra en eski elemani *deger'e yazip siler.
 * Tampon kapatilmis VE bos ise TAMPON_KAPALI doner. */
int  tampon_cikar(Tampon *t, int *deger, const char *kimlik);

/* ---- Iki kilit birden tutan tuketici icin (Deney 3: zit sirada kilit) ---- */

/* Kilidi alir (gerekirse bekler). Beklerken tampon kapanirsa (program bitiyor)
 * TAMPON_KAPALI doner ve kilit alinmamis olur. */
int  tampon_kilitle(Tampon *t, const char *kimlik);

/* tampon_kilitle ile alinan kilidi birakir. */
void tampon_kilit_birak(Tampon *t, const char *kimlik);

/* tampon_ekle ile ayni, ama kilit ZATEN ELDE olmali (kilidi almaz/birakmaz). */
int  tampon_ekle_kilitli(Tampon *t, int deger, const char *kimlik);

/* ------------------------------------------------------------------------- */

/* Tamponlari BIRLIKTE kapatir ve bekleyen tum is parcaciklarini uyandirir.
 * Bir tamponun kilidi, baska bir tamponun kapanmasini bekleyen biri tarafindan
 * tutuluyor olabilir; bu yuzden hepsi sirayla tekrar tekrar denenir. */
void tampon_kapat_hepsi(Tampon *tamponlar, int adet);

/* O anki eleman sayisini dondurur (izleme/loglama icin). */
int  tampon_adet(Tampon *t);

/* Ayrilan bellegi ve kilitleri serbest birakir. */
void tampon_yoket(Tampon *t);

#endif /* TAMPON_H */
