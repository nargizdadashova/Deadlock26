/*
 * logger.c - Is parcacigi guvenli loglama modulunun gerceklemesi
 * Arayuz icin bkz. logger.h
 *
 * SINIF: Logger
 *   Tum is parcaciklarinin ortak kullandigi cikti nesnesidir. Kendi mutex'i
 *   sayesinde ayni anda gelen satirlar birbirine karismaz.
 */

#include <stdarg.h>   /* va_list: degisken sayida parametre (printf gibi) */
#include "common/logger.h"
#include "common/utils.h"

#define LOG_MESAJ_UZUNLUK 256   /* tek bir log mesajinin en fazla uzunlugu */

/* logger_init: Logger'i hazirlar; dosya yolu verildiyse dosyayi acar ("kurucu"). */
int logger_init(Logger *l, const char *file_path)
{
    if (l == NULL) {
        return LOGGER_ERROR;
    }

    l->file     = NULL;
    l->start_ms = simdi_ms();      /* sure damgalari buna gore hesaplanir */

    /* Dosya istendiyse ac. "w": varsa icerigini silip bastan yazar. */
    if (file_path != NULL) {
        l->file = fopen(file_path, "w");
        if (l->file == NULL) {
            return LOGGER_ERROR;
        }
    }

    if (pthread_mutex_init(&l->lock, NULL) != 0) {
        if (l->file != NULL) {
            fclose(l->file);
            l->file = NULL;
        }
        return LOGGER_ERROR;
    }
    return LOGGER_OK;
}

/* logger_log: Bir satiri "[sure] [kaynak] mesaj" bicimiyle ekrana ve dosyaya yazar. */
void logger_log(Logger *l, const char *source, const char *format, ...)
{
    char    message[LOG_MESAJ_UZUNLUK];
    va_list args;
    long long elapsed;

    if (l == NULL || source == NULL || format == NULL) {
        return;
    }

    /* 1) Mesaji KILIT DISINDA hazirla: bicimlendirme zaman alir, kilidi
     *    gereksiz yere tutarak diger is parcaciklarini bekletmek istemeyiz. */
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);  /* tasma korumali */
    va_end(args);

    /* 2) Gecen sureyi hesapla */
    elapsed = simdi_ms() - l->start_ms;

    /* 3) Yazma islemi KRITIK BOLGE: satirlar birbirine karismasin */
    pthread_mutex_lock(&l->lock);

    printf("[%6lld ms] [%s] %s\n", elapsed, source, message);
    fflush(stdout);                      /* hemen ekrana bas */

    if (l->file != NULL) {
        fprintf(l->file, "[%6lld ms] [%s] %s\n", elapsed, source, message);
        fflush(l->file);                 /* program coksa bile kayit kalsin */
    }

    pthread_mutex_unlock(&l->lock);
}

/* logger_close: Dosyayi kapatir ve kilidi yok eder ("yikici"). */
void logger_close(Logger *l)
{
    if (l == NULL) {
        return;
    }
    if (l->file != NULL) {
        fclose(l->file);
        l->file = NULL;
    }
    pthread_mutex_destroy(&l->lock);
}
