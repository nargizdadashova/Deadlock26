/*
 * main.c - Program giris noktasi
 *
 * Kullanim:  bin\main.exe <yapilandirma_dosyasi>
 * Ornek:     bin\main.exe configs\deney1.txt
 *
 * Uretim, tuketim, kilit alma/birakma ve kilitlenme olaylari loglanir
 * (ekrana ve cikti.txt dosyasina). Program sonunda ozet ve performans
 * olcumleri yazdirilir.
 *
 * Akis: config oku -> logger ac -> sistemi kur -> calistir -> ozet yaz -> temizle
 */

#include <stdio.h>
#include "config.h"
#include "sistem.h"
#include "olcumler.h"
#include "common/logger.h"
#include "common/utils.h"

#define LOG_DOSYASI "cikti.txt"   /* teslimde istenen terminal ciktisi icin */

int main(int argc, char *argv[])
{
    Config config;
    Logger logger;
    Sistem sistem;
    char   hata[256];

    /* Komut satiri: tek arguman, yapilandirma dosyasinin yolu */
    if (argc != 2) {
        fprintf(stderr, "Kullanim: %s <yapilandirma_dosyasi>\n", argv[0]);
        return 1;
    }

    utils_baslat();                   /* Windows'ta hassas zamanlayici (sure olcumleri icin sart) */

    /* 1) Yapilandirma dosyasini oku */
    if (config_load(&config, argv[1], hata, sizeof(hata)) != CONFIG_OK) {
        fprintf(stderr, "Yapilandirma hatasi: %s\n", hata);
        utils_bitir();
        return 1;
    }

    /* 2) Logger'i ac (ekran + cikti.txt) */
    if (logger_init(&logger, LOG_DOSYASI) != LOGGER_OK) {
        fprintf(stderr, "Log dosyasi acilamadi: %s\n", LOG_DOSYASI);
        utils_bitir();
        return 1;
    }
    config_print(&config, &logger);

    /* 3) Nesneleri kur */
    if (sistem_kur(&sistem, &config, &logger) != SISTEM_TAMAM) {
        logger_close(&logger);
        utils_bitir();
        return 1;
    }

    /* 4) Calistir, sonuclari yazdir, temizle */
    sistem_calistir(&sistem);
    sistem_ozet_yazdir(&sistem);
    olcumler_yazdir(&sistem, &logger);

    sistem_yoket(&sistem);
    logger_close(&logger);
    utils_bitir();
    return 0;
}
