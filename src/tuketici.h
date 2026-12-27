/*
 * tuketici.h - Tuketici is parcacigi modulu
 *
 * Tuketici, giris tamponundan bir eleman alir (tampondan silinir), isleme
 * suresi (sure_ms) kadar bekleyerek hesaplamayi simule eder. Eger bir cikti
 * tamponu verilmisse (B>C3>A gibi) islenen elemani o tampona ekler; yani
 * hem tuketici hem uretici gibi davranir. cikti NULL ise sadece tuketir.
 *
 * IKI KILIT BIRDEN (odevin Deney 3 notu): cikti tamponu olan tuketici,
 * elemani aktarirken once GIRIS, sonra CIKTI tamponunun kilidini alir ve
 * ikisini birden tutar. A>C1>B ve B>C3>A gibi ters yonlu iki tuketici varsa
 * kilitler ZIT SIRADA alinmis olur: A-B / B-A kilitlenmesi olusabilir.
 * Kilitlenme izleyicisi bunu tespit edip kullaniciya gosterir.
 */

#ifndef TUKETICI_H
#define TUKETICI_H

#include <pthread.h>
#include "config.h"           /* CONFIG_NAME_LEN icin */
#include "tampon.h"
#include "deadlock.h"
#include "common/logger.h"

#define TUKETICI_TAMAM  0
#define TUKETICI_HATA  -1

typedef struct {
    /* --- Yapilandirma --- */
    char      id[CONFIG_NAME_LEN];  /* "C1" */
    Tampon   *giris;                /* tukettigi tampon */
    Tampon   *cikti;                /* islenen veriyi ekledigi tampon; NULL olabilir */
    Logger   *logger;
    int       sure_ms;              /* bir elemani isleme suresi */

    /* --- Kilitlenme izleme (istege bagli) --- */
    DeadlockMonitor *izleyici;      /* NULL ise izleme yok */
    int              yuva;          /* izleyicideki yuva (sira) numarasi */

    /* --- Calisma durumu --- */
    pthread_t is_parcacigi;
    int       basladi;

    /* --- Olcumler --- */
    long      tuketilen;            /* giris tamponundan alinan eleman sayisi */
    long      uretilen;             /* cikti tamponuna eklenen eleman sayisi */
    long long bloke_ms;             /* tampon islemlerinde gecen toplam sure */
} Tuketici;

/* cikti NULL verilebilir (sadece tuketen tuketici). */
int  tuketici_baslat(Tuketici *t, const char *id, Tampon *giris,
                     Tampon *cikti, int sure_ms, Logger *logger);

/* Is parcacigini kilitlenme izleyicisine baglar (tuketici_calistir'dan once). */
void tuketici_izleyici_bagla(Tuketici *t, DeadlockMonitor *izleyici, int yuva);

int  tuketici_calistir(Tuketici *t);
void tuketici_bekle(Tuketici *t);

#endif /* TUKETICI_H */
