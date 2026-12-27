/*
 * uretici.c - Uretici is parcacigi modulunun gerceklemesi
 * Arayuz icin bkz. uretici.h
 *
 * SINIF: Uretici
 *   Kendi is parcacigiyla calisir. Her aralik_ms'de bir sayi uretir ve cikti
 *   tamponuna ekler. Ne kadar uretti, ne kadar bloke kaldi kendisi sayar.
 */

#include <stdio.h>
#include <string.h>
#include "uretici.h"
#include "common/utils.h"

/* Is parcacigi giris noktasi. pthread_create tek bir void* alir,
 * biz de ona Uretici nesnesinin adresini veriyoruz. */
static void *uretici_dongu(void *arg)
{
    Uretici *u = (Uretici *)arg;
    int deger = 0;                       /* uretilen tamsayi: 0, 1, 2, ... */

    deadlock_attach(u->izleyici, u->yuva);   /* "ben su yuvayim" (izleme yoksa etkisiz) */

    while (1) {
        long long once;
        int       sonuc;

        bekle_ms(u->aralik_ms);          /* uretim araligini simule et */

        /* tampon_ekle icinde gecen sure = bu is parcaciginin bloke oldugu sure
         * (tampon dolu veya kilit baska is parcaciginda olabilir) */
        once  = simdi_ms();
        sonuc = tampon_ekle(u->cikti, deger, u->id);
        u->bloke_ms += simdi_ms() - once;

        if (sonuc != TAMPON_TAMAM) {
            break;                       /* tampon kapandi: program bitiyor */
        }

        u->uretilen++;
        logger_log(u->logger, u->id, "%s tamponuna %d eklendi (doluluk: %d)",
                   u->cikti->ad, deger, tampon_adet(u->cikti));
        deger++;
    }

    logger_log(u->logger, u->id, "durdu (toplam %ld uretim)", u->uretilen);
    return NULL;
}

/* uretici_baslat: Nesneyi hazirlar ("kurucu"). Is parcacigini henuz baslatmaz. */
int uretici_baslat(Uretici *u, const char *id, Tampon *cikti,
                   int aralik_ms, Logger *logger)
{
    if (u == NULL || id == NULL || cikti == NULL || logger == NULL
        || aralik_ms <= 0) {
        return URETICI_HATA;
    }
    memset(u, 0, sizeof(*u));            /* sayaclar ve bayraklar sifirlansin */
    snprintf(u->id, sizeof(u->id), "%s", id);
    u->cikti     = cikti;
    u->logger    = logger;
    u->aralik_ms = aralik_ms;
    u->izleyici  = NULL;                 /* izleme sonradan baglanir */
    u->yuva      = -1;
    return URETICI_TAMAM;
}

/* uretici_izleyici_bagla: Kilitlenme izleyicisindeki yuva numarasini kaydeder. */
void uretici_izleyici_bagla(Uretici *u, DeadlockMonitor *izleyici, int yuva)
{
    if (u != NULL) {
        u->izleyici = izleyici;
        u->yuva     = yuva;
    }
}

/* uretici_calistir: pthread_create ile is parcacigini baslatir (uretici_dongu calisir). */
int uretici_calistir(Uretici *u)
{
    if (u == NULL) {
        return URETICI_HATA;
    }
    if (pthread_create(&u->is_parcacigi, NULL, uretici_dongu, u) != 0) {
        return URETICI_HATA;
    }
    u->basladi = 1;
    return URETICI_TAMAM;
}

/* uretici_bekle: pthread_join ile is parcaciginin bitmesini bekler. */
void uretici_bekle(Uretici *u)
{
    if (u != NULL && u->basladi) {
        pthread_join(u->is_parcacigi, NULL);
        u->basladi = 0;
    }
}
