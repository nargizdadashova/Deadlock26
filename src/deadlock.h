/*
 * deadlock.h - Kilitlenme (deadlock) tespit modulu
 *
 * NASIL CALISIR?
 *  1) Durum tablosu: Her is parcacigi icin "su an ne bekliyor?" (kilit mi,
 *     dolu tampon mu, bos tampon mu) ve her tampon kilidi icin "kim tutuyor?"
 *     bilgisi tutulur. Tampon modulu bu bilgiyi her kilit/bekleme olayinda
 *     gunceller (atomik degiskenlerle; sicak yolda ekstra kilit yoktur).
 *
 *  2) Izleyici is parcacigi: Her 'period_ms' ms'de bir tabloya bakar.
 *     'threshold_ms' suresinden uzun suredir bekleyen is parcacigi "bloke"
 *     sayilir (kisa, normal beklemeler yanlis alarm uretmesin diye).
 *
 *  3) Tespit (azaltma / reduction yontemi):
 *       - Bloke OLMAYAN her is parcacigi "canli"dir.
 *       - Bloke bir is parcacigi, onu bekledigi seyden cikarabilecek biri
 *         canliysa canli sayilir:
 *            kilit bekliyorsa -> kilidi tutan canliysa,
 *            dolu tampon bekliyorsa -> o tamponu tuketen biri canliysa,
 *            bos tampon bekliyorsa  -> o tampona ureten biri canliysa.
 *       - Bu islem degisiklik kalmayana dek tekrarlanir. Canli sayilamayan
 *         is parcaciklari KILITLENMIS kumedir.
 *     Boylece hem mutex kilitlenmesi (A-B / B-A siralamasi) hem de tampon
 *     doluluguna bagli dongusel bagimlilik tek algoritmayla yakalanir.
 *
 *  4) Gosterim: dongusel bekleme zinciri (wait-for graph), bloke is
 *     parcaciklari ve kaynak cekismesi loglanir.
 *
 * Modul kilitlenmeyi COZMEZ, sadece tespit edip gosterir. Kilitlenen is
 * parcaciklari program suresi dolup tamponlar kapatilana kadar bekler.
 */

#ifndef DEADLOCK_H
#define DEADLOCK_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include "common/logger.h"

#define DEADLOCK_NAME_LEN        16
#define DEADLOCK_MAX_THREADS     32   /* uint32_t maskesine sigmasi icin <= 32 */
#define DEADLOCK_MAX_RESOURCES    8

#define DEADLOCK_OK      0
#define DEADLOCK_ERROR  -1

/* Bir is parcaciginin ne beklediginin turu */
typedef enum {
    WAIT_NONE = 0,   /* beklemiyor, calisiyor */
    WAIT_LOCK,       /* bir tamponun KILIDINI bekliyor */
    WAIT_FULL,       /* tampon DOLU: yer acilmasini bekliyor (uretici) */
    WAIT_EMPTY       /* tampon BOS: veri gelmesini bekliyor (tuketici) */
} WaitType;

/* Izlenen tek bir is parcaciginin kaydi */
typedef struct {
    char        id[DEADLOCK_NAME_LEN];
    int         input_res;            /* tukettigi tampon indeksi, yoksa -1 */
    int         output_res;           /* urettigi tampon indeksi, yoksa -1 */
    atomic_int  wait_type;            /* WaitType */
    atomic_int  wait_res;             /* beklenen tampon indeksi */
    atomic_llong wait_since_ms;       /* bekleme baslangic zamani */
} DeadlockThread;

typedef struct {
    /* --- Izlenen nesneler --- */
    DeadlockThread threads[DEADLOCK_MAX_THREADS];
    int            thread_count;
    char           res_names[DEADLOCK_MAX_RESOURCES][DEADLOCK_NAME_LEN];
    int            res_count;
    atomic_int     lock_owner[DEADLOCK_MAX_RESOURCES]; /* kilidi tutan thread indeksi, yoksa -1 */

    /* --- Ayarlar --- */
    Logger *logger;
    int     period_ms;                /* kontrol araligi */
    int     threshold_ms;             /* bu sureden uzun bekleyen "bloke" sayilir */

    /* --- Izleyici is parcacigi --- */
    pthread_t  monitor;
    int        started;
    atomic_int running;

    /* --- Olcumler (sadece izleyici thread yazar; stop'tan sonra okunur) --- */
    int deadlock_count;               /* tespit edilen kilitlenme sayisi */
} DeadlockMonitor;

/* ---------------- Kurulum ---------------- */

int  deadlock_init(DeadlockMonitor *m, Logger *logger, int period_ms, int threshold_ms);

/* Izlenecek bir tampon ekler; indeksini doner (hata: -1). */
int  deadlock_add_resource(DeadlockMonitor *m, const char *name);

/* Izlenecek bir is parcacigi ekler; yuva (slot) indeksini doner (hata: -1).
 * input_res / output_res tampon indeksleridir, yoksa -1. */
int  deadlock_add_thread(DeadlockMonitor *m, const char *id, int input_res, int output_res);

/* Is parcacigi KENDI baslangicinda cagirir: "ben bu yuvayim" der. */
void deadlock_attach(DeadlockMonitor *m, int slot);

/* ---------------- Izleyici ---------------- */

int  deadlock_start(DeadlockMonitor *m);
void deadlock_stop(DeadlockMonitor *m);

int  deadlock_count(const DeadlockMonitor *m);

/* ------ Tampon modulunun cagirdigi kancalar (m NULL veya thread bagli degilse
 *        hicbir sey yapmaz). Cagiran is parcacigi adina islem yapar. ------ */

void deadlock_wait_begin(DeadlockMonitor *m, WaitType type, int res);
void deadlock_wait_end(DeadlockMonitor *m);
void deadlock_lock_acquired(DeadlockMonitor *m, int res);
void deadlock_lock_released(DeadlockMonitor *m, int res);

#endif /* DEADLOCK_H */
