/*
 * olcumler.h - Performans olcumlerinin hesaplanmasi ve raporlanmasi
 *
 * Odevin istedigi olcumler:
 *   - Verim (throughput)             : saniyede tampondan cikarilan / eklenen eleman
 *   - Ortalama bekleme sureleri      : bir elemanin tamponda gecirdigi sure (kuyruk
 *                                      bekleme) ve is parcacigi islem basina bloke sure
 *   - Is parcacigi bloke olma sureleri
 *   - CPU kullanimi (istege bagli)   : surecin CPU zamani / gecen gercek sure
 *   - Kilitlenme sikligi             : kilitlenme sayisi ve dakikadaki sayisi
 *
 * Calisma bittikten (butun is parcaciklari bittikten) SONRA cagrilmalidir.
 */

#ifndef OLCUMLER_H
#define OLCUMLER_H

#include "sistem.h"
#include "common/logger.h"

typedef struct {
    double gecen_sn;                  /* gercek calisma suresi (saniye) */
    long   eklenen;                   /* tum tamponlara eklenen toplam eleman */
    long   cikarilan;                 /* tum tamponlardan cikarilan toplam eleman */
    double verim_ekleme;              /* eleman / sn */
    double verim_tuketim;             /* eleman / sn */
    double ort_kuyruk_bekleme_ms;     /* bir elemanin tamponda ortalama kalma suresi */
    double ort_bloke_uretici_ms;      /* uretici islemi basina ortalama bloke sure */
    double ort_bloke_tuketici_ms;     /* tuketici islemi basina ortalama bloke sure */
    long long toplam_bloke_ms;        /* tum is parcaciklarinin toplam bloke suresi */
    double cpu_yuzde;                 /* tek bir cekirdege gore CPU kullanimi (%) */
    int    kilitlenme;                /* tespit edilen kilitlenme sayisi */
    double kilitlenme_dakika;         /* dakikadaki kilitlenme sayisi */
} Olcumler;

/* Sistemden olcumleri hesaplar. */
void olcumler_hesapla(const Sistem *s, Olcumler *m);

/* Olcumleri logger ile yazdirir. */
void olcumler_yazdir(const Sistem *s, Logger *logger);

#endif /* OLCUMLER_H */
