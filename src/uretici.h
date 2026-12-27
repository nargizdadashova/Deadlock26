/*
 * uretici.h - Uretici is parcacigi modulu
 *
 * Uretici, belirli aralikla (aralik_ms) bir tamsayi uretip cikti tamponuna
 * ekler. Tampon doluysa tampon_ekle() icinde bekler. Tampon kapatilinca
 * (program sona erince) dongu biter ve is parcacigi sonlanir.
 *
 * Kullanim sirasi:
 *   Uretici u;
 *   uretici_baslat(&u, "P1", &tampon_a, 10, &logger);  // nesneyi hazirla
 *   uretici_calistir(&u);                              // is parcacigini baslat
 *   ...
 *   uretici_bekle(&u);                                 // bitmesini bekle (join)
 */

#ifndef URETICI_H
#define URETICI_H

#include <pthread.h>
#include "config.h"           /* CONFIG_NAME_LEN icin */
#include "tampon.h"
#include "deadlock.h"
#include "common/logger.h"

#define URETICI_TAMAM  0
#define URETICI_HATA  -1

typedef struct {
    /* --- Yapilandirma --- */
    char      id[CONFIG_NAME_LEN];  /* "P1" */
    Tampon   *cikti;                /* urettigi veriyi ekledigi tampon */
    Logger   *logger;
    int       aralik_ms;            /* iki uretim arasindaki sure */

    /* --- Kilitlenme izleme (istege bagli) --- */
    DeadlockMonitor *izleyici;      /* NULL ise izleme yok */
    int              yuva;          /* izleyicideki yuva (sira) numarasi */

    /* --- Calisma durumu --- */
    pthread_t is_parcacigi;
    int       basladi;              /* 1 ise is parcacigi olusturuldu (bitmesini beklemek icin) */

    /* --- Olcumler (sadece kendi is parcacigi yazar, bittikten sonra okunur) --- */
    long      uretilen;             /* basariyla eklenen eleman sayisi */
    long long bloke_ms;             /* tampon_ekle icinde gecen toplam sure */
} Uretici;

/* Nesneyi hazirlar. Gecersiz parametrede URETICI_HATA doner. */
int  uretici_baslat(Uretici *u, const char *id, Tampon *cikti,
                    int aralik_ms, Logger *logger);

/* Is parcacigini kilitlenme izleyicisine baglar (uretici_calistir'dan once). */
void uretici_izleyici_bagla(Uretici *u, DeadlockMonitor *izleyici, int yuva);

/* Is parcacigini baslatir. Basarisizsa URETICI_HATA doner. */
int  uretici_calistir(Uretici *u);

/* Is parcacigi bitene kadar bekler (baslamadiysa hicbir sey yapmaz). */
void uretici_bekle(Uretici *u);

#endif /* URETICI_H */
