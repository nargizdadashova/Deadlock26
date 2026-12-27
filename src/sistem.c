/*
 * sistem.c - Sistem modulunun gerceklemesi
 * Arayuz icin bkz. sistem.h
 *
 * SINIF: Sistem
 *   Butun nesnelerin (tamponlar, ureticiler, tuketiciler, kilitlenme
 *   izleyicisi) sahibidir. Config'ten nesneleri kurar, birbirine baglar,
 *   calistirir ve sure dolunca duzgunce kapatir.
 */

#include <string.h>
#include "sistem.h"
#include "common/utils.h"

/* Adi verilen tamponun adresini doner, yoksa NULL. */
static Tampon *tampon_bul(Sistem *s, const char *ad)
{
    int i;
    for (i = 0; i < s->tampon_sayisi; i++) {
        if (strcmp(s->tamponlar[i].ad, ad) == 0) {
            return &s->tamponlar[i];
        }
    }
    return NULL;
}

/*
 * sistem_kur: Config'teki tanimlara gore tum nesneleri olusturur ("kurucu").
 *   1) Izleyiciyi hazirlar
 *   2) Her tamponu olusturur ve izleyiciye AYNI indeksle kaynak olarak kaydeder
 *   3) Her is parcacigi icin giris/cikti tamponlarini bulur, izleyiciye kaydeder
 *      ve Uretici ya da Tuketici nesnesini hazirlar
 * Herhangi bir adim basarisiz olursa o ana kadar olusanlari temizleyip hata doner.
 */
int sistem_kur(Sistem *s, const Config *c, Logger *logger)
{
    int i;

    if (s == NULL || c == NULL || logger == NULL) {
        return SISTEM_HATA;
    }
    memset(s, 0, sizeof(*s));
    s->logger  = logger;
    s->sure_sn = c->duration_s;

    if (deadlock_init(&s->izleyici, logger, SISTEM_DEADLOCK_PERIYOT_MS,
                      SISTEM_DEADLOCK_ESIK_MS) != DEADLOCK_OK) {
        return SISTEM_HATA;
    }

    /* 1) Tamponlari olustur; her biri izleyicide ayni indeksle kaynak olarak kaydolur */
    for (i = 0; i < c->buffer_count; i++) {
        Tampon *t = &s->tamponlar[s->tampon_sayisi];

        if (tampon_baslat(t, c->buffers[i].name, c->buffers[i].size, logger) != TAMPON_TAMAM
            || deadlock_add_resource(&s->izleyici, c->buffers[i].name) != s->tampon_sayisi) {
            logger_log(logger, "SISTEM", "'%s' tamponu olusturulamadi", c->buffers[i].name);
            sistem_yoket(s);             /* o ana kadar olusanlari temizle */
            return SISTEM_HATA;
        }
        tampon_izleyici_bagla(t, &s->izleyici, s->tampon_sayisi);
        s->tampon_sayisi++;
    }

    /* 2) Is parcaciklarini olustur (henuz calistirmadan) */
    for (i = 0; i < c->thread_count; i++) {
        const ConfigThread *ct = &c->threads[i];
        Tampon *giris = tampon_bul(s, ct->input);    /* ureticide "" -> NULL */
        Tampon *cikti = tampon_bul(s, ct->output);   /* yoksa NULL */
        int     giris_no = giris != NULL ? (int)(giris - s->tamponlar) : -1;
        int     cikti_no = cikti != NULL ? (int)(cikti - s->tamponlar) : -1;
        int     yuva = deadlock_add_thread(&s->izleyici, ct->id, giris_no, cikti_no);
        int     sonuc;

        if (yuva < 0) {
            sonuc = -1;
        } else if (ct->type == THREAD_PRODUCER) {
            Uretici *u = &s->ureticiler[s->uretici_sayisi];

            sonuc = uretici_baslat(u, ct->id, cikti, ct->interval_ms, logger);
            if (sonuc == URETICI_TAMAM) {
                uretici_izleyici_bagla(u, &s->izleyici, yuva);
                s->uretici_sayisi++;
            }
        } else {
            Tuketici *t = &s->tuketiciler[s->tuketici_sayisi];

            sonuc = tuketici_baslat(t, ct->id, giris, cikti, ct->interval_ms, logger);
            if (sonuc == TUKETICI_TAMAM) {
                tuketici_izleyici_bagla(t, &s->izleyici, yuva);
                s->tuketici_sayisi++;
            }
        }
        if (sonuc != 0) {
            logger_log(logger, "SISTEM", "'%s' is parcacigi olusturulamadi", ct->id);
            sistem_yoket(s);
            return SISTEM_HATA;
        }
    }
    return SISTEM_TAMAM;
}

/*
 * sistem_calistir: Programin asil calisma kismi.
 * Izleyiciyi ve is parcaciklarini baslatir, ana is parcacigi sure_sn kadar
 * uyur, sonra kapanis sirasi uygulanir: izleyici durur -> tamponlar kapanir
 * (bekleyenler uyanir) -> tum is parcaciklarinin bitmesi beklenir. Gercek sure ve
 * CPU zamani da burada olculur.
 */
void sistem_calistir(Sistem *s)
{
    int i;
    int hata = 0;
    long long baslangic_ms = simdi_ms();    /* gercek sureyi ve CPU kullanimini olcmek icin */
    long long baslangic_cpu = cpu_ms();

    logger_log(s->logger, "SISTEM", "basliyor: %d tampon, %d uretici, %d tuketici, sure %d sn",
               s->tampon_sayisi, s->uretici_sayisi, s->tuketici_sayisi, s->sure_sn);

    /* 1) Once izleyiciyi, sonra tum is parcaciklarini baslat */
    if (deadlock_start(&s->izleyici) != DEADLOCK_OK) {
        logger_log(s->logger, "SISTEM", "kilitlenme izleyicisi baslatilamadi");
        hata = 1;
    }
    for (i = 0; i < s->uretici_sayisi && !hata; i++) {
        if (uretici_calistir(&s->ureticiler[i]) != URETICI_TAMAM) {
            hata = 1;
        }
    }
    for (i = 0; i < s->tuketici_sayisi && !hata; i++) {
        if (tuketici_calistir(&s->tuketiciler[i]) != TUKETICI_TAMAM) {
            hata = 1;
        }
    }

    /* 2) Sure dolana kadar bekle (hata varsa hemen kapanisa gec) */
    if (hata) {
        logger_log(s->logger, "SISTEM", "baslatma hatasi, kapatiliyor");
    } else {
        bekle_ms(s->sure_sn * 1000);
    }

    /* 3) Izleyiciyi durdur, sonra tamponlari kapat: bekleyen tum is
     *    parcaciklari uyanir ve sonlanir. */
    deadlock_stop(&s->izleyici);
    logger_log(s->logger, "SISTEM", "sure doldu, tamponlar kapatiliyor");
    tampon_kapat_hepsi(s->tamponlar, s->tampon_sayisi);

    /* 4) Hepsinin bitmesini bekle (join) */
    for (i = 0; i < s->uretici_sayisi; i++) {
        uretici_bekle(&s->ureticiler[i]);
    }
    for (i = 0; i < s->tuketici_sayisi; i++) {
        tuketici_bekle(&s->tuketiciler[i]);
    }
    s->gecen_ms        = simdi_ms() - baslangic_ms;
    s->cpu_kullanim_ms = cpu_ms() - baslangic_cpu;
    logger_log(s->logger, "SISTEM", "tum is parcaciklari sonlandi");
}

/* sistem_ozet_yazdir: Her is parcaciginin urettigi/tukettigi eleman sayisini ve
 * bloke kaldigi sureyi loglar. Is parcaciklari bittikten sonra cagrilir. */
void sistem_ozet_yazdir(const Sistem *s)
{
    int  i;

    logger_log(s->logger, "OZET", "---------- IS PARCACIGI OZETI ----------");
    for (i = 0; i < s->uretici_sayisi; i++) {
        const Uretici *u = &s->ureticiler[i];
        logger_log(s->logger, "OZET", "%-4s uretilen: %6ld   bloke: %lld ms",
                   u->id, u->uretilen, u->bloke_ms);
    }
    for (i = 0; i < s->tuketici_sayisi; i++) {
        const Tuketici *t = &s->tuketiciler[i];
        logger_log(s->logger, "OZET",
                   "%-4s tuketilen: %5ld   uretilen: %5ld   bloke: %lld ms",
                   t->id, t->tuketilen, t->uretilen, t->bloke_ms);
    }
}

/* sistem_yoket: Tamponlarin bellegini ve kilitlerini serbest birakir ("yikici"). */
void sistem_yoket(Sistem *s)
{
    int i;
    if (s == NULL) {
        return;
    }
    for (i = 0; i < s->tampon_sayisi; i++) {
        tampon_yoket(&s->tamponlar[i]);
    }
    s->tampon_sayisi = 0;
}
