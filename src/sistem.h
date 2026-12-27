/*
 * sistem.h - Butun sistemi bir arada tutan modul
 *
 * Config'teki tanimlardan tamponlari, ureticileri ve tuketicileri kurar,
 * kilitlenme izleyicisini baslatir, belirlenen sure boyunca calistirir,
 * sonra duzgun sekilde kapatir.
 *
 * Kullanim sirasi:
 *   Sistem s;
 *   sistem_kur(&s, &config, &logger);   // nesneleri olustur
 *   sistem_calistir(&s);                // t saniye calis, kapat, bitmelerini bekle
 *   sistem_ozet_yazdir(&s);             // sayaclari ve olcumleri yazdir
 *   sistem_yoket(&s);                   // bellegi serbest birak
 */

#ifndef SISTEM_H
#define SISTEM_H

#include "config.h"
#include "tampon.h"
#include "uretici.h"
#include "tuketici.h"
#include "deadlock.h"
#include "common/logger.h"

#define SISTEM_TAMAM  0
#define SISTEM_HATA  -1

/* Kilitlenme izleyicisinin ayarlari */
#define SISTEM_DEADLOCK_PERIYOT_MS  100   /* izleyici her 100 ms'de bir kontrol eder */
#define SISTEM_DEADLOCK_ESIK_MS     300   /* 300 ms'den uzun bekleyen "bloke" sayilir */

typedef struct {
    Tampon   tamponlar[CONFIG_MAX_BUFFERS];
    int      tampon_sayisi;

    Uretici  ureticiler[CONFIG_MAX_THREADS];
    int      uretici_sayisi;

    Tuketici tuketiciler[CONFIG_MAX_THREADS];
    int      tuketici_sayisi;

    DeadlockMonitor izleyici;         /* kilitlenme tespit modulu */

    int      sure_sn;                 /* ne kadar calisacagi (saniye) */
    Logger  *logger;

    /* --- Olculen gercek degerler (sistem_calistir doldurur) --- */
    long long gecen_ms;               /* gercek calisma suresi */
    long long cpu_kullanim_ms;        /* bu surede harcanan toplam CPU zamani */
} Sistem;

/* Config'e gore tum nesneleri olusturur (is parcaciklarini henuz baslatmaz). */
int  sistem_kur(Sistem *s, const Config *c, Logger *logger);

/* Izleyiciyi ve is parcaciklarini baslatir, sure_sn kadar bekler, tamponlari
 * kapatir ve butun is parcaciklarinin bitmesini bekler. */
void sistem_calistir(Sistem *s);

/* Her is parcaciginin sayaclarini, toplamlari ve kilitlenme sayisini loglar. */
void sistem_ozet_yazdir(const Sistem *s);

/* Tamponlari serbest birakir. Is parcaciklari bittikten SONRA cagrilmali. */
void sistem_yoket(Sistem *s);

#endif /* SISTEM_H */
