/*
 * logger.h - Is parcacigi guvenli loglama modulu
 *
 * Birden fazla is parcacigi ayni anda yazdiginda satirlarin birbirine
 * karismamasi icin her satir TEK PARCA ve kilit altinda yazilir.
 * Her satirin basina programin baslangicindan beri gecen sure eklenir:
 *
 *   [  1234 ms] [P1] A tamponuna 42 eklendi
 *
 * Cikti hem ekrana (stdout) hem de (istenirse) bir dosyaya yazilir.
 * Dosya, teslimde istenen "terminal ciktisi" icin kullanilabilir.
 *
 * Ornek kullanim:
 *   Logger log;
 *   logger_init(&log, "cikti.txt");          // dosya yoksa NULL verin
 *   logger_log(&log, "P1", "A tamponuna %d eklendi", 42);
 *   logger_close(&log);
 */

#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>
#include <pthread.h>

/* Logger islemlerinin donus kodlari */
#define LOGGER_OK     0
#define LOGGER_ERROR -1

typedef struct {
    FILE           *file;        /* log dosyasi; NULL ise sadece ekrana yazilir */
    pthread_mutex_t lock;        /* ayni anda tek thread yazsin diye */
    long long       start_ms;    /* logger baslangic zamani (sure hesabi icin) */
} Logger;

/* Logger'i hazirlar. file_path NULL ise dosyaya yazilmaz.
 * Basarili ise LOGGER_OK, dosya acilamazsa LOGGER_ERROR doner. */
int  logger_init(Logger *l, const char *file_path);

/* Bir satir log yazar. 'source' kaydi yazan is parcaciginin veya modulun adidir
 * ("P1", "C2", "DEADLOCK" ...). 'format' printf ile aynidir.
 * Satir sonuna otomatik '\n' eklenir. */
void logger_log(Logger *l, const char *source, const char *format, ...);

/* Dosyayi kapatir ve kilidi serbest birakir. */
void logger_close(Logger *l);

#endif /* LOGGER_H */
