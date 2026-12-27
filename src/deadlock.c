/*
 * deadlock.c - Kilitlenme tespit modulunun gerceklemesi
 * Algoritmanin genel aciklamasi icin bkz. deadlock.h
 *
 * SINIF: DeadlockMonitor
 *   Kendi is parcacigiyla calisan bir "gozlemci"dir. Diger is parcaciklari
 *   (tampon fonksiyonlari araciligiyla) ne bekledigini ve hangi kilidi
 *   tuttugunu bu nesnenin durum tablosuna yazar; izleyici periyodik olarak
 *   bu tabloyu okuyup kilitlenme olup olmadigina karar verir.
 *
 *   Tablo alanlari atomik oldugu icin yazan ve okuyan taraf ayrica mutex
 *   kullanmaz. Izleyici tablonun "anlik goruntusunu" kendi yerel dizilerine
 *   kopyalar ve hesaplamayi bu kopya uzerinde yapar.
 */

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "deadlock.h"
#include "common/utils.h"

/* Bu is parcaciginin yuva indeksi. _Thread_local: her is parcacigi kendi
 * kopyasini gorur, bu yuzden kancalara ayrica kimlik gecirmemiz gerekmez. */
static _Thread_local int t_slot = -1;

/* ------------------------------------------------------------------ */
/* Kurulum                                                             */
/* ------------------------------------------------------------------ */

/* deadlock_init: Izleyiciyi hazirlar ("kurucu"). Henuz is parcacigi baslatmaz.
 *   period_ms   : kac ms'de bir kontrol yapilacak
 *   threshold_ms: bu sureden uzun bekleyen is parcacigi "bloke" sayilir */
int deadlock_init(DeadlockMonitor *m, Logger *logger, int period_ms, int threshold_ms)
{
    int i;

    if (m == NULL || logger == NULL || period_ms <= 0 || threshold_ms <= 0) {
        return DEADLOCK_ERROR;
    }
    memset(m, 0, sizeof(*m));
    m->logger       = logger;
    m->period_ms    = period_ms;
    m->threshold_ms = threshold_ms;
    for (i = 0; i < DEADLOCK_MAX_RESOURCES; i++) {
        atomic_store(&m->lock_owner[i], -1);       /* baslangicta kilit kimsede degil */
    }
    return DEADLOCK_OK;
}

/* deadlock_add_resource: Izlenecek bir tamponu (kaynagi) kaydeder; indeksini doner. */
int deadlock_add_resource(DeadlockMonitor *m, const char *name)
{
    if (m == NULL || name == NULL || m->res_count >= DEADLOCK_MAX_RESOURCES) {
        return -1;
    }
    snprintf(m->res_names[m->res_count], DEADLOCK_NAME_LEN, "%s", name);
    return m->res_count++;
}

/* deadlock_add_thread: Izlenecek bir is parcacigini kaydeder; yuva indeksini doner.
 * input_res / output_res, tespit algoritmasinin "bu tamponu kim bosaltir /
 * kim doldurur?" sorusunu cevaplamasi icin gereklidir. */
int deadlock_add_thread(DeadlockMonitor *m, const char *id, int input_res, int output_res)
{
    DeadlockThread *t;

    if (m == NULL || id == NULL || m->thread_count >= DEADLOCK_MAX_THREADS) {
        return -1;
    }
    t = &m->threads[m->thread_count];
    snprintf(t->id, DEADLOCK_NAME_LEN, "%s", id);
    t->input_res  = input_res;
    t->output_res = output_res;
    atomic_store(&t->wait_type, WAIT_NONE);
    atomic_store(&t->wait_res, -1);
    atomic_store(&t->wait_since_ms, 0);
    return m->thread_count++;
}

/* deadlock_attach: Is parcacigi kendi icinden cagirir; yuva numarasini
 * thread-local degiskene yazar. Kancalar bu numarayla calisir. */
void deadlock_attach(DeadlockMonitor *m, int slot)
{
    if (m != NULL && slot >= 0 && slot < m->thread_count) {
        t_slot = slot;
    }
}

/* ------------------------------------------------------------------ */
/* Kancalar (tampon modulu cagirir)                                    */
/* Hepsi cagiran is parcacigi adina durum tablosunu gunceller. Izleme   */
/* bagli degilse (m == NULL veya t_slot < 0) hicbir sey yapmaz.        */
/* ------------------------------------------------------------------ */

/* deadlock_wait_begin: "su tamponu su sebeple beklemeye basliyorum" */
void deadlock_wait_begin(DeadlockMonitor *m, WaitType type, int res)
{
    DeadlockThread *t;

    if (m == NULL || t_slot < 0) {
        return;
    }
    t = &m->threads[t_slot];
    /* Once ayrintilar, EN SON tur yazilir: izleyici turu gordugunde digerleri hazirdir */
    atomic_store(&t->wait_res, res);
    atomic_store(&t->wait_since_ms, simdi_ms());
    atomic_store(&t->wait_type, type);
}

/* deadlock_wait_end: "beklemem bitti, calisiyorum" */
void deadlock_wait_end(DeadlockMonitor *m)
{
    if (m == NULL || t_slot < 0) {
        return;
    }
    atomic_store(&m->threads[t_slot].wait_type, WAIT_NONE);
}

/* deadlock_lock_acquired / released: tamponun kilidini kimin tuttugunu gunceller */
void deadlock_lock_acquired(DeadlockMonitor *m, int res)
{
    if (m == NULL || t_slot < 0 || res < 0 || res >= DEADLOCK_MAX_RESOURCES) {
        return;
    }
    atomic_store(&m->lock_owner[res], t_slot);
}

void deadlock_lock_released(DeadlockMonitor *m, int res)
{
    if (m == NULL || t_slot < 0 || res < 0 || res >= DEADLOCK_MAX_RESOURCES) {
        return;
    }
    atomic_store(&m->lock_owner[res], -1);
}

/* ------------------------------------------------------------------ */
/* Tespit algoritmasi                                                  */
/* ------------------------------------------------------------------ */

/* Bir kaynagin adini guvenle doner. */
static const char *res_name(const DeadlockMonitor *m, int res)
{
    return (res >= 0 && res < m->res_count) ? m->res_names[res] : "?";
}

/* "A kilidi" / "A dolu" / "A bos" gibi kisa bir bekleme etiketi uretir. */
static void wait_label(const DeadlockMonitor *m, int type, int res, char *out, size_t size)
{
    switch (type) {
    case WAIT_LOCK:  snprintf(out, size, "%s kilidi", res_name(m, res)); break;
    case WAIT_FULL:  snprintf(out, size, "%s dolu",   res_name(m, res)); break;
    case WAIT_EMPTY: snprintf(out, size, "%s bos",    res_name(m, res)); break;
    default:         snprintf(out, size, "-");                           break;
    }
}

/* buf metninin sonuna bicimlendirilmis metin ekler (tasma korumali). */
static void append(char *buf, size_t size, const char *format, ...)
{
    size_t  len = strlen(buf);
    va_list args;

    if (len >= size - 1) {
        return;
    }
    va_start(args, format);
    vsnprintf(buf + len, size - len, format, args);
    va_end(args);
}

/*
 * find_dead_set: Kilitlenmis is parcaciklari kumesini bulur (azaltma yontemi).
 *
 * Fikir: "Kim ilerleyebilir?" sorusunu adim adim cevapliyoruz.
 *   - Bloke olmayan herkes zaten ilerliyor -> canli.
 *   - Bloke biri, bekledigi kisi canliysa o da canli olur.
 *     (Ornek: C1, A kilidini bekliyor; A'yi P1 tutuyor ve P1 canli ->
 *      P1 er gec kilidi birakir, C1 de canlidir.)
 *   - Yeni canli bulundukca liste tekrar taranir (bir kisinin canli olmasi
 *     baska birini de ilerletebilir). Degisiklik olmayinca durulur.
 *   - Sonunda canli sayilamayanlar birbirini sonsuza dek bekliyordur.
 *
 * Donus: bit maskesi; i. bit 1 ise i. is parcacigi kilitlenmistir.
 */
static uint32_t find_dead_set(const DeadlockMonitor *m, const int type[], const int res[],
                              const int owner[], const int blocked[])
{
    int      live[DEADLOCK_MAX_THREADS];
    int      n = m->thread_count;
    int      i, j, changed;
    uint32_t dead = 0;

    /* 1) Bloke olmayanlar canlidir */
    for (i = 0; i < n; i++) {
        live[i] = !blocked[i];
    }

    /* 2) Bloke olanlari, ilerleyebiliyorsa canli say; degisiklik kalmayana dek tekrarla */
    do {
        changed = 0;
        for (i = 0; i < n; i++) {
            int can_proceed = 0;

            if (live[i]) {
                continue;
            }
            if (res[i] < 0 || res[i] >= m->res_count) {
                can_proceed = 1;                       /* bilgi eksik: guvenli tarafta kal */
            } else if (type[i] == WAIT_LOCK) {
                int o = owner[res[i]];                 /* kilidi tutan */
                can_proceed = (o < 0) || live[o];      /* bos ise alir, tutan canliysa birakir */
            } else if (type[i] == WAIT_FULL) {
                for (j = 0; j < n; j++) {              /* o tamponu tuketen canli var mi? */
                    if (m->threads[j].input_res == res[i] && live[j]) {
                        can_proceed = 1;
                    }
                }
            } else if (type[i] == WAIT_EMPTY) {
                for (j = 0; j < n; j++) {              /* o tampona ureten canli var mi? */
                    if (m->threads[j].output_res == res[i] && live[j]) {
                        can_proceed = 1;
                    }
                }
            } else {
                can_proceed = 1;
            }

            if (can_proceed) {
                live[i] = 1;
                changed = 1;
            }
        }
    } while (changed);

    /* 3) Canli sayilamayanlar kilitlenmistir */
    for (i = 0; i < n; i++) {
        if (!live[i]) {
            dead |= (1u << i);
        }
    }
    return dead;
}

/* successor: Wait-for (bekleme) grafiginde bir is parcaciginin "kimi bekledigini"
 * bulur: kilit bekliyorsa kilidi tutani, dolu tampon bekliyorsa o tamponu
 * tuketeni, bos tampon bekliyorsa o tampona ureteni. Sadece kilitlenmis kume
 * icinden secer; bulamazsa -1 doner. Dongu zinciri bu fonksiyonla cikarilir. */
static int successor(const DeadlockMonitor *m, int type, int res, const int owner[], uint32_t dead)
{
    int j;

    if (res < 0 || res >= m->res_count) {
        return -1;
    }
    if (type == WAIT_LOCK) {
        j = owner[res];
        if (j >= 0 && ((dead >> j) & 1u)) {
            return j;
        }
    } else if (type == WAIT_FULL) {
        for (j = 0; j < m->thread_count; j++) {
            if (((dead >> j) & 1u) && m->threads[j].input_res == res) {
                return j;
            }
        }
    } else if (type == WAIT_EMPTY) {
        for (j = 0; j < m->thread_count; j++) {
            if (((dead >> j) & 1u) && m->threads[j].output_res == res) {
                return j;
            }
        }
    }
    return -1;
}

/*
 * report_deadlock: Kilitlenmeyi kullaniciya gosterir (loglar).
 *   1) Bloke is parcaciklari: her biri ne bekliyor, hangi kilitleri tutuyor
 *   2) Dongusel bekleme: kumeden birinden baslayip successor() ile ilerlenir;
 *      daha once gecilen bir dugume gelinince dongu bulunmus olur.
 *      Ornek cikti: C1 -(B kilidi)-> C4 -(A kilidi)-> C1
 *   3) Kaynak cekismesi: her tamponun kilidini kim tutuyor, kac kisi bekliyor
 */
static void report_deadlock(const DeadlockMonitor *m, const int type[], const int res[],
                            const int owner[], const int blocked[], uint32_t dead)
{
    char line[320], label[64], held[96];
    int  pos[DEADLOCK_MAX_THREADS], path[DEADLOCK_MAX_THREADS];
    int  i, r, k;
    int  len = 0, cur = -1, dead_count = 0;

    for (i = 0; i < m->thread_count; i++) {
        if ((dead >> i) & 1u) {
            dead_count++;
            if (cur < 0) {
                cur = i;
            }
        }
    }

    logger_log(m->logger, "DEADLOCK",
               "*** KILITLENME TESPIT EDILDI (#%d): %d is parcacigi bloke ***",
               m->deadlock_count, dead_count);

    /* 1) Bloke olmus is parcaciklari: ne bekliyor, hangi kilitleri tutuyor */
    for (i = 0; i < m->thread_count; i++) {
        if (!((dead >> i) & 1u)) {
            continue;
        }
        wait_label(m, type[i], res[i], label, sizeof(label));
        held[0] = '\0';
        for (r = 0; r < m->res_count; r++) {
            if (owner[r] == i) {
                append(held, sizeof(held), "%s ", m->res_names[r]);
            }
        }
        logger_log(m->logger, "DEADLOCK", "  bloke: %-4s bekledigi: %-10s tuttugu kilitler: %s",
                   m->threads[i].id, label, held[0] ? held : "-");
    }

    /* 2) Dongusel bekleme: ardil zincirini, bir dugum tekrar edene dek izle */
    for (i = 0; i < m->thread_count; i++) {
        pos[i] = -1;
    }
    while (cur >= 0 && pos[cur] < 0) {
        pos[cur]   = len;
        path[len++] = cur;
        cur = successor(m, type[cur], res[cur], owner, dead);
    }
    if (cur >= 0) {
        line[0] = '\0';
        for (k = pos[cur]; k < len; k++) {
            wait_label(m, type[path[k]], res[path[k]], label, sizeof(label));
            append(line, sizeof(line), "%s -(%s)-> ", m->threads[path[k]].id, label);
        }
        append(line, sizeof(line), "%s", m->threads[cur].id);
        logger_log(m->logger, "DEADLOCK", "  dongusel bekleme: %s", line);
    } else {
        logger_log(m->logger, "DEADLOCK", "  dongusel bekleme zinciri cikarilamadi");
    }

    /* 3) Kaynak cekismesi: her tamponda kim tutuyor, kac is parcacigi bekliyor */
    for (r = 0; r < m->res_count; r++) {
        int lock_w = 0, full_w = 0, empty_w = 0;

        for (i = 0; i < m->thread_count; i++) {
            if (!blocked[i] || res[i] != r) {
                continue;
            }
            if (type[i] == WAIT_LOCK)       lock_w++;
            else if (type[i] == WAIT_FULL)  full_w++;
            else if (type[i] == WAIT_EMPTY) empty_w++;
        }
        if (lock_w + full_w + empty_w > 0) {
            logger_log(m->logger, "DEADLOCK",
                       "  kaynak cekismesi: %s kilidini tutan: %s | bekleyen -> kilit: %d, dolu: %d, bos: %d",
                       m->res_names[r],
                       owner[r] >= 0 ? m->threads[owner[r]].id : "-",
                       lock_w, full_w, empty_w);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Izleyici is parcacigi                                               */
/* ------------------------------------------------------------------ */

/*
 * monitor_loop: Izleyici is parcaciginin ana dongusu.
 * Her period_ms'de bir: tablonun kopyasini al -> kilitlenmis kumeyi bul ->
 * YENI bir kilitlenmeyse say ve raporla.
 * 'previous' sayesinde ayni kilitlenme her turda tekrar tekrar sayilmaz:
 * kilitlenme suruyorken (kumeye sonradan katilan is parcaciklari olsa bile)
 * yeni kilitlenme sayilmaz. Kume bosalinca "kilitlenme cozuldu" yazilir.
 */
static void *monitor_loop(void *arg)
{
    DeadlockMonitor *m = (DeadlockMonitor *)arg;
    uint32_t previous = 0;         /* bir onceki kontrolde bildirilen kume */

    while (atomic_load(&m->running)) {
        int       type[DEADLOCK_MAX_THREADS], res[DEADLOCK_MAX_THREADS];
        int       blocked[DEADLOCK_MAX_THREADS];
        int       owner[DEADLOCK_MAX_RESOURCES];
        long long now;
        uint32_t  dead;
        int       i;

        bekle_ms(m->period_ms);
        if (!atomic_load(&m->running)) {
            break;
        }

        /* 1) Durum tablosunun anlik goruntusunu al */
        now = simdi_ms();
        for (i = 0; i < m->thread_count; i++) {
            DeadlockThread *t = &m->threads[i];
            type[i] = atomic_load(&t->wait_type);
            res[i]  = atomic_load(&t->wait_res);
            blocked[i] = (type[i] != WAIT_NONE) &&
                         (now - atomic_load(&t->wait_since_ms) >= m->threshold_ms);
        }
        for (i = 0; i < m->res_count; i++) {
            owner[i] = atomic_load(&m->lock_owner[i]);
        }

        /* 2) Kilitlenmis kumeyi bul */
        dead = find_dead_set(m, type, res, owner, blocked);

        if (dead != 0 && previous == 0) {
            /* YENI kilitlenme: say ve goster */
            m->deadlock_count++;
            report_deadlock(m, type, res, owner, blocked, dead);
        } else if (dead == 0 && previous != 0) {
            logger_log(m->logger, "DEADLOCK", "kilitlenme cozuldu");
        }
        previous = dead;
    }
    return NULL;
}

/* deadlock_start / deadlock_stop: Izleyici is parcacigini baslatir / durdurur (join). */
int deadlock_start(DeadlockMonitor *m)
{
    if (m == NULL || m->started) {
        return DEADLOCK_ERROR;
    }
    atomic_store(&m->running, 1);
    if (pthread_create(&m->monitor, NULL, monitor_loop, m) != 0) {
        atomic_store(&m->running, 0);
        return DEADLOCK_ERROR;
    }
    m->started = 1;
    return DEADLOCK_OK;
}

void deadlock_stop(DeadlockMonitor *m)
{
    if (m != NULL && m->started) {
        atomic_store(&m->running, 0);
        pthread_join(m->monitor, NULL);
        m->started = 0;
    }
}

/* Olcum okuyucular: olcumler modulu kullanir (izleyici durduktan sonra). */
int deadlock_count(const DeadlockMonitor *m)
{
    return m != NULL ? m->deadlock_count : 0;
}
