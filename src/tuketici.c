/*
 * tuketici.c - Tuketici is parcacigi modulunun gerceklemesi
 * Arayuz icin bkz. tuketici.h
 *
 * SINIF: Tuketici
 *   Kendi is parcacigiyla calisir. Giris tamponundan eleman alir, sure_ms
 *   kadar "isler", cikti tamponu varsa elemani oraya aktarir.
 */

#include <stdio.h>
#include <string.h>
#include "tuketici.h"
#include "common/utils.h"

/*
 * aktar_cift_kilit: Elemani cikti tamponuna, IKI KILIDI BIRDEN TUTARAK aktarir.
 *   Sira: 1) GIRIS tamponunun kilidi  2) CIKTI tamponunun kilidi  3) ekleme.
 * A>C1>B tuketicisi once A sonra B; B>C3>A tuketicisi once B sonra A kilidini
 * alir -> kilitler ZIT SIRADA: klasik kilitlenme senaryosu (hold and wait).
 * Donus: TAMPON_TAMAM; program bitip tampon kapandiysa TAMPON_KAPALI.
 */
static int aktar_cift_kilit(Tuketici *t, int deger)
{
    long long once = simdi_ms();
    int       sonuc;

    sonuc = tampon_kilitle(t->giris, t->id);                /* 1. kilit */
    if (sonuc == TAMPON_TAMAM) {
        sonuc = tampon_kilitle(t->cikti, t->id);            /* 2. kilit (1. ELDEYKEN) */
        if (sonuc == TAMPON_TAMAM) {
            sonuc = tampon_ekle_kilitli(t->cikti, deger, t->id);
            tampon_kilit_birak(t->cikti, t->id);
        }
        tampon_kilit_birak(t->giris, t->id);
    }
    t->bloke_ms += simdi_ms() - once;
    return sonuc;
}

/* tuketici_dongu: Is parcacigi giris noktasi. al -> isle -> (varsa) aktar
 * dongusunu, tampon kapanana kadar tekrarlar. */
static void *tuketici_dongu(void *arg)
{
    Tuketici *t = (Tuketici *)arg;
    int deger;

    deadlock_attach(t->izleyici, t->yuva);   /* "ben su yuvayim" (izleme yoksa etkisiz) */

    while (1) {
        long long once;
        int       sonuc;

        /* 1) Giris tamponundan al. Tampon bossa burada bekleriz. */
        once  = simdi_ms();
        sonuc = tampon_cikar(t->giris, &deger, t->id);
        t->bloke_ms += simdi_ms() - once;
        if (sonuc != TAMPON_TAMAM) {
            break;                       /* tampon kapali ve bos: is bitti */
        }
        t->tuketilen++;
        logger_log(t->logger, t->id, "%s tamponundan %d alindi (doluluk: %d)",
                   t->giris->ad, deger, tampon_adet(t->giris));

        /* 2) Hesaplamayi simule et */
        bekle_ms(t->sure_ms);

        /* 3) Cikti tamponu varsa islenen veriyi oraya ekle (B>C3>A).
         *    Iki kilit birden tutularak aktarilir (bkz. aktar_cift_kilit). */
        if (t->cikti != NULL) {
            sonuc = aktar_cift_kilit(t, deger);
            if (sonuc != TAMPON_TAMAM) {
                break;                   /* cikti tamponu kapandi */
            }
            t->uretilen++;
            logger_log(t->logger, t->id, "%s tamponuna %d eklendi (doluluk: %d)",
                       t->cikti->ad, deger, tampon_adet(t->cikti));
        }
    }

    logger_log(t->logger, t->id, "durdu (tuketilen: %ld, uretilen: %ld)",
               t->tuketilen, t->uretilen);
    return NULL;
}

/* tuketici_baslat: Nesneyi hazirlar ("kurucu"). Is parcacigini henuz baslatmaz. */
int tuketici_baslat(Tuketici *t, const char *id, Tampon *giris,
                    Tampon *cikti, int sure_ms, Logger *logger)
{
    if (t == NULL || id == NULL || giris == NULL || logger == NULL
        || sure_ms <= 0) {
        return TUKETICI_HATA;
    }
    memset(t, 0, sizeof(*t));
    snprintf(t->id, sizeof(t->id), "%s", id);
    t->giris      = giris;
    t->cikti      = cikti;               /* NULL ise sadece tuketir */
    t->logger     = logger;
    t->sure_ms    = sure_ms;
    t->izleyici   = NULL;                /* izleme sonradan baglanir */
    t->yuva       = -1;
    return TUKETICI_TAMAM;
}

/* tuketici_izleyici_bagla: Kilitlenme izleyicisindeki yuva numarasini kaydeder. */
void tuketici_izleyici_bagla(Tuketici *t, DeadlockMonitor *izleyici, int yuva)
{
    if (t != NULL) {
        t->izleyici = izleyici;
        t->yuva     = yuva;
    }
}

/* tuketici_calistir / tuketici_bekle: is parcacigini baslatir / bitmesini bekler. */
int tuketici_calistir(Tuketici *t)
{
    if (t == NULL) {
        return TUKETICI_HATA;
    }
    if (pthread_create(&t->is_parcacigi, NULL, tuketici_dongu, t) != 0) {
        return TUKETICI_HATA;
    }
    t->basladi = 1;
    return TUKETICI_TAMAM;
}

void tuketici_bekle(Tuketici *t)
{
    if (t != NULL && t->basladi) {
        pthread_join(t->is_parcacigi, NULL);
        t->basladi = 0;
    }
}
