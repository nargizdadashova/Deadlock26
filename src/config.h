/*
 * config.h - Yapilandirma dosyasi ayristiricisi (parser)
 *
 * Dosya bicimi (odev metnindeki ornek):
 *
 *   A[22]        // A tamponu, kapasite 22
 *   B[12]
 *   t:20         // program 20 saniye calisir
 *   P1>A         // P1 uretici, A'ya uretir
 *   A>C1         // C1 tuketici, A'dan tuketir
 *   B>C3>A       // C3 tuketici, B'den tuketir ve A'ya uretir
 *   P1:2         // P1 her 2 ms'de bir calisir
 *   C1:2
 *
 * Kurallar:
 *   - "//" ile baslayan kisim yorumdur, bos satirlar atlanir.
 *   - Satirlarin dosyadaki SIRASI onemli degildir (parser birden fazla tur okur).
 *   - Hatali dosyada program coker degil, satir numarali hata mesaji doner.
 */

#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>
#include "common/logger.h"

#define CONFIG_NAME_LEN     16   /* tampon ve is parcacigi adlari icin */
#define CONFIG_MAX_BUFFERS   8   /* en fazla kac tampon tanimlanabilir */
#define CONFIG_MAX_THREADS  32   /* en fazla kac is parcacigi tanimlanabilir */

/* Donus kodlari */
#define CONFIG_OK      0
#define CONFIG_ERROR  -1

/* Is parcacigi turu: tuketici ayrica bir tampona uretiyorsa 'output' dolu olur */
typedef enum {
    THREAD_PRODUCER,
    THREAD_CONSUMER
} ThreadType;

/* Tek bir tamponun tanimi: "A[22]" */
typedef struct {
    char name[CONFIG_NAME_LEN];   /* "A" */
    int  size;                    /* kapasite: 22 */
} ConfigBuffer;

/* Tek bir is parcaciginin tanimi */
typedef struct {
    char       id[CONFIG_NAME_LEN];      /* "P1", "C3" */
    ThreadType type;                     /* uretici mi, tuketici mi */
    char       input[CONFIG_NAME_LEN];   /* tukettigi tampon; ureticide bos "" */
    char       output[CONFIG_NAME_LEN];  /* urettigi tampon; tuketicide cogunlukla bos "" */
    int        interval_ms;              /* calisma araligi / suresi (ms) */
} ConfigThread;

/* Dosyanin tamami */
typedef struct {
    ConfigBuffer buffers[CONFIG_MAX_BUFFERS];
    int          buffer_count;
    ConfigThread threads[CONFIG_MAX_THREADS];
    int          thread_count;
    int          duration_s;              /* "t:20" -> 20 saniye */
} Config;

/* Dosyayi okuyup c'yi doldurur.
 * Basarili ise CONFIG_OK doner. Hatada CONFIG_ERROR doner ve 'err' icine
 * Turkce hata mesaji yazar (err NULL olabilir). */
int  config_load(Config *c, const char *path, char *err, size_t err_size);

/* Okunan yapilandirmayi logger ile yazdirir (dogrulama / hata ayiklama icin). */
void config_print(const Config *c, Logger *logger);

#endif /* CONFIG_H */
