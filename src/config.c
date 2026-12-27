/*
 * config.c - Yapilandirma dosyasi ayristiricisinin gerceklemesi
 * Arayuz icin bkz. config.h
 *
 * Calisma mantigi: dosya 3 TUR okunur, boylece satir sirasi onemli olmaz:
 *   1. tur: tampon tanimlari        A[22]
 *   2. tur: baglantilar             P1>A , A>C1 , B>C3>A
 *   3. tur: sureler ve zamanlamalar t:20 , P1:2
 * (Baglantilar tamponlarin, zamanlamalar is parcaciklarinin bilinmesini gerektirir.)
 *
 * SINIF: Config
 *   Dosyadaki tanimlari bellekte tutan nesnedir. Sistem modulu nesneleri
 *   bu bilgilere gore kurar.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include "config.h"

#define LINE_MAX_LEN 256   /* dosyadaki bir satirin en fazla uzunlugu */

/* Satir turleri; ayni zamanda hangi turda islenecegini belirtir */
#define KIND_BUFFER  1
#define KIND_LINK    2
#define KIND_TIMING  3

/* ------------------------------------------------------------------ */
/* Yardimci fonksiyonlar                                               */
/* ------------------------------------------------------------------ */

/* Hata mesajini 'err' icine yazar. line_no > 0 ise basina "satir N:" ekler. */
static void set_error(char *err, size_t err_size, int line_no,
                      const char *format, ...)
{
    va_list args;
    int offset = 0;

    if (err == NULL || err_size == 0) {
        return;
    }
    if (line_no > 0) {
        offset = snprintf(err, err_size, "satir %d: ", line_no);
        if (offset < 0 || (size_t)offset >= err_size) {
            return;
        }
    }
    va_start(args, format);
    vsnprintf(err + offset, err_size - (size_t)offset, format, args);
    va_end(args);
}

/* Metnin basindaki ve sonundaki bosluklari kirpar (yerinde degistirir). */
static char *trim(char *s)
{
    char *end;

    while (*s != '\0' && isspace((unsigned char)*s)) {
        s++;
    }
    if (*s == '\0') {
        return s;
    }
    end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) {
        end--;
    }
    end[1] = '\0';
    return s;
}

/* "123" gibi metni pozitif tamsayiya cevirir; "12abc", "0", "-5" reddedilir. */
static int parse_positive_int(const char *s, int *out)
{
    char *end;
    long  value;

    if (*s == '\0') {
        return -1;
    }
    value = strtol(s, &end, 10);
    if (*end != '\0' || value <= 0 || value > 1000000) {
        return -1;
    }
    *out = (int)value;
    return 0;
}

/* Ad gecerli mi (bos degil, kisa, sadece harf/rakam/_)? Gecerliyse dst'ye kopyalar. */
static int copy_name(char *dst, const char *src)
{
    size_t len = strlen(src);
    size_t i;

    if (len == 0 || len >= CONFIG_NAME_LEN) {
        return -1;
    }
    for (i = 0; i < len; i++) {
        if (!isalnum((unsigned char)src[i]) && src[i] != '_') {
            return -1;
        }
    }
    memcpy(dst, src, len + 1);
    return 0;
}

/* Adi verilen tamponun dizideki indeksini doner, yoksa -1. */
static int find_buffer(const Config *c, const char *name)
{
    int i;
    for (i = 0; i < c->buffer_count; i++) {
        if (strcmp(c->buffers[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

/* Kimligi verilen is parcaciginin indeksini doner, yoksa -1. */
static int find_thread(const Config *c, const char *id)
{
    int i;
    for (i = 0; i < c->thread_count; i++) {
        if (strcmp(c->threads[i].id, id) == 0) {
            return i;
        }
    }
    return -1;
}

/* Yeni bir is parcacigi ekler. Basarili ise 0, hatada -1 doner. */
static int add_thread(Config *c, const char *id, ThreadType type,
                      const char *input, const char *output,
                      int line_no, char *err, size_t err_size)
{
    ConfigThread *t;

    if (find_thread(c, id) >= 0) {
        set_error(err, err_size, line_no,
                  "'%s' kimligi birden fazla kez tanimlanmis", id);
        return -1;
    }
    if (c->thread_count >= CONFIG_MAX_THREADS) {
        set_error(err, err_size, line_no,
                  "en fazla %d is parcacigi tanimlanabilir", CONFIG_MAX_THREADS);
        return -1;
    }
    t = &c->threads[c->thread_count];
    if (copy_name(t->id, id) != 0) {
        set_error(err, err_size, line_no, "gecersiz is parcacigi adi '%s'", id);
        return -1;
    }
    t->type = type;
    snprintf(t->input,  sizeof(t->input),  "%s", input);
    snprintf(t->output, sizeof(t->output), "%s", output);
    t->interval_ms = 0;               /* 3. turda doldurulacak; 0 = henuz verilmedi */
    c->thread_count++;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Satir ayristiricilari (her satir turu icin bir fonksiyon)           */
/* ------------------------------------------------------------------ */

/* "A[22]" satirini isler. */
static int parse_buffer_line(Config *c, char *line, int line_no,
                             char *err, size_t err_size)
{
    char *open  = strchr(line, '[');
    char *close = strchr(line, ']');
    char *name;
    int   size;

    /* ']' var mi, '[' den sonra mi ve arkasinda fazladan bir sey yok mu? */
    if (close == NULL || close < open || *trim(close + 1) != '\0') {
        set_error(err, err_size, line_no,
                  "gecersiz tampon tanimi, beklenen bicim: A[boyut]");
        return -1;
    }
    *open  = '\0';
    *close = '\0';
    name = trim(line);

    if (parse_positive_int(trim(open + 1), &size) != 0) {
        set_error(err, err_size, line_no,
                  "tampon boyutu pozitif bir tamsayi olmali");
        return -1;
    }
    if (find_buffer(c, name) >= 0) {
        set_error(err, err_size, line_no, "'%s' tamponu birden fazla tanimlanmis", name);
        return -1;
    }
    if (c->buffer_count >= CONFIG_MAX_BUFFERS) {
        set_error(err, err_size, line_no,
                  "en fazla %d tampon tanimlanabilir", CONFIG_MAX_BUFFERS);
        return -1;
    }
    if (copy_name(c->buffers[c->buffer_count].name, name) != 0) {
        set_error(err, err_size, line_no, "gecersiz tampon adi '%s'", name);
        return -1;
    }
    c->buffers[c->buffer_count].size = size;
    c->buffer_count++;
    return 0;
}

/* "P1>A", "A>C1" veya "B>C3>A" satirini isler. */
static int parse_link_line(Config *c, char *line, int line_no,
                           char *err, size_t err_size)
{
    char *tokens[3];
    int   count = 0;
    char *tok   = strtok(line, ">");

    while (tok != NULL) {
        if (count == 3) {
            set_error(err, err_size, line_no,
                      "baglanti en fazla 3 parcadan olusabilir (ornek: B>C3>A)");
            return -1;
        }
        tokens[count++] = trim(tok);
        tok = strtok(NULL, ">");
    }

    if (count == 2) {
        if (find_buffer(c, tokens[0]) >= 0) {
            /* "A>C1": ilk parca tampon -> ikincisi TUKETICI */
            return add_thread(c, tokens[1], THREAD_CONSUMER, tokens[0], "",
                              line_no, err, err_size);
        }
        /* "P1>A": ilk parca tampon degil -> URETICI, ikincisi tampon olmali */
        if (find_buffer(c, tokens[1]) < 0) {
            set_error(err, err_size, line_no,
                      "'%s' veya '%s' tanimli bir tampon olmali", tokens[0], tokens[1]);
            return -1;
        }
        return add_thread(c, tokens[0], THREAD_PRODUCER, "", tokens[1],
                          line_no, err, err_size);
    }

    if (count == 3) {
        /* "B>C3>A": tampon > tuketici > tampon */
        if (find_buffer(c, tokens[0]) < 0 || find_buffer(c, tokens[2]) < 0) {
            set_error(err, err_size, line_no,
                      "'%s' ve '%s' tanimli birer tampon olmali", tokens[0], tokens[2]);
            return -1;
        }
        return add_thread(c, tokens[1], THREAD_CONSUMER, tokens[0], tokens[2],
                          line_no, err, err_size);
    }

    set_error(err, err_size, line_no, "gecersiz baglanti tanimi");
    return -1;
}

/* "t:20" veya "P1:2" satirini isler. */
static int parse_timing_line(Config *c, char *line, int line_no,
                             char *err, size_t err_size)
{
    char *colon = strchr(line, ':');
    char *key;
    int   value;
    int   index;

    *colon = '\0';
    key = trim(line);
    if (parse_positive_int(trim(colon + 1), &value) != 0) {
        set_error(err, err_size, line_no, "'%s' icin deger pozitif bir tamsayi olmali", key);
        return -1;
    }

    if (strcmp(key, "t") == 0) {
        c->duration_s = value;               /* calisma suresi (saniye) */
        return 0;
    }
    index = find_thread(c, key);
    if (index < 0) {
        set_error(err, err_size, line_no,
                  "'%s' icin zamanlama verilmis ama bu kimlikte is parcacigi tanimli degil", key);
        return -1;
    }
    c->threads[index].interval_ms = value;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Dosya okuma ve dogrulama                                            */
/* ------------------------------------------------------------------ */

/* Dosyayi basa sarip bir tur okur; sadece 'pass' turune ait satirlari isler. */
static int read_pass(FILE *f, Config *c, int pass, char *err, size_t err_size)
{
    char raw[LINE_MAX_LEN];
    int  line_no = 0;

    rewind(f);
    while (fgets(raw, sizeof(raw), f) != NULL) {
        size_t len = strlen(raw);
        char  *comment;
        char  *line;
        int    kind;
        int    result;

        line_no++;

        /* Satir tampondan uzunsa sonu '\n' icermez (dosya sonu degilse) */
        if (len == sizeof(raw) - 1 && raw[len - 1] != '\n' && !feof(f)) {
            set_error(err, err_size, line_no, "satir cok uzun (en fazla %d karakter)",
                      LINE_MAX_LEN - 2);
            return -1;
        }

        comment = strstr(raw, "//");         /* yorumu at */
        if (comment != NULL) {
            *comment = '\0';
        }
        line = trim(raw);
        if (*line == '\0') {
            continue;                        /* bos satir */
        }

        /* Satirin turunu belirle */
        if (strchr(line, '[') != NULL)       kind = KIND_BUFFER;
        else if (strchr(line, '>') != NULL)  kind = KIND_LINK;
        else if (strchr(line, ':') != NULL)  kind = KIND_TIMING;
        else {
            set_error(err, err_size, line_no, "taninmayan satir: '%s'", line);
            return -1;
        }

        if (kind != pass) {
            continue;                        /* bu turun isi degil */
        }

        if (kind == KIND_BUFFER) {
            result = parse_buffer_line(c, line, line_no, err, err_size);
        } else if (kind == KIND_LINK) {
            result = parse_link_line(c, line, line_no, err, err_size);
        } else {
            result = parse_timing_line(c, line, line_no, err, err_size);
        }
        if (result != 0) {
            return -1;
        }
    }
    return 0;
}

/* Tum dosya okunduktan sonra yapilandirmanin butunlugunu kontrol eder. */
static int validate(const Config *c, char *err, size_t err_size)
{
    int i;
    int producers = 0;
    int consumers = 0;

    if (c->buffer_count < 1) {
        set_error(err, err_size, 0, "en az bir tampon tanimlanmali");
        return -1;
    }
    if (c->duration_s <= 0) {
        set_error(err, err_size, 0, "calisma suresi (t:saniye) tanimlanmamis");
        return -1;
    }
    if (c->thread_count < 3) {
        set_error(err, err_size, 0, "en az 3 is parcacigi tanimlanmali (bulunan: %d)",
                  c->thread_count);
        return -1;
    }
    for (i = 0; i < c->thread_count; i++) {
        if (c->threads[i].interval_ms <= 0) {
            set_error(err, err_size, 0, "'%s' icin zamanlama (ornek: %s:10) verilmemis",
                      c->threads[i].id, c->threads[i].id);
            return -1;
        }
        if (c->threads[i].type == THREAD_PRODUCER) producers++;
        else                                       consumers++;
    }
    if (producers == 0 || consumers == 0) {
        set_error(err, err_size, 0, "en az bir uretici ve bir tuketici tanimlanmali");
        return -1;
    }
    return 0;
}

/* config_load: Dosyayi acar, 3 turda okur, sonra butunluk kontrolu yapar.
 * Ilk hatada durur ve hata mesajini 'err' icine yazar. */
int config_load(Config *c, const char *path, char *err, size_t err_size)
{
    FILE *f;
    int   pass;

    if (c == NULL || path == NULL) {
        set_error(err, err_size, 0, "gecersiz parametre");
        return CONFIG_ERROR;
    }
    memset(c, 0, sizeof(*c));                /* tum alanlari sifirla */

    f = fopen(path, "r");
    if (f == NULL) {
        set_error(err, err_size, 0, "dosya acilamadi: %s", path);
        return CONFIG_ERROR;
    }

    for (pass = KIND_BUFFER; pass <= KIND_TIMING; pass++) {
        if (read_pass(f, c, pass, err, err_size) != 0) {
            fclose(f);
            return CONFIG_ERROR;
        }
    }
    fclose(f);

    if (validate(c, err, err_size) != 0) {
        return CONFIG_ERROR;
    }
    return CONFIG_OK;
}

/* config_print: Okunan yapilandirmayi [CONFIG] satirlari olarak loglar. */
void config_print(const Config *c, Logger *logger)
{
    int i;

    logger_log(logger, "CONFIG", "Calisma suresi: %d sn", c->duration_s);
    for (i = 0; i < c->buffer_count; i++) {
        logger_log(logger, "CONFIG", "Tampon %s: kapasite %d",
                   c->buffers[i].name, c->buffers[i].size);
    }
    for (i = 0; i < c->thread_count; i++) {
        const ConfigThread *t = &c->threads[i];
        if (t->type == THREAD_PRODUCER) {
            logger_log(logger, "CONFIG", "Uretici  %s: %s tamponuna uretir, aralik %d ms",
                       t->id, t->output, t->interval_ms);
        } else if (t->output[0] != '\0') {
            logger_log(logger, "CONFIG", "Tuketici %s: %s tamponundan tuketir, %s tamponuna uretir, sure %d ms",
                       t->id, t->input, t->output, t->interval_ms);
        } else {
            logger_log(logger, "CONFIG", "Tuketici %s: %s tamponundan tuketir, sure %d ms",
                       t->id, t->input, t->interval_ms);
        }
    }
}
