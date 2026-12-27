/*
 * olcumler.c - Performans olcumlerinin gerceklemesi
 * Arayuz icin bkz. olcumler.h
 *
 * SINIF: Olcumler
 *   Calisma bittikten sonra tampon ve is parcacigi sayaclarini toplayip
 *   odevin istedigi olcumlere (verim, bekleme, bloke, CPU, kilitlenme)
 *   donusturur. Sonuclari logger ile ekrana ve cikti.txt dosyasina yazar.
 */

#include <string.h>   /* memset */
#include "olcumler.h"

/* Bolen sifir ise 0 doner (bos calismada NaN yazmayalim). */
static double bol(double pay, double payda)
{
    return payda > 0.0 ? pay / payda : 0.0;
}

/*
 * olcumler_hesapla: Sayaclardan olcumleri hesaplar.
 *   verim          = cikarilan (veya eklenen) eleman / gecen saniye
 *   kuyruk bekleme = elemanlarin tamponda kaldigi toplam sure / cikarilan eleman
 *   ort. bloke     = tampon islemlerinde bekleme suresi / islem sayisi
 *   CPU yuzdesi    = harcanan CPU zamani / gecen gercek sure
 *   kilitlenme sikligi = kilitlenme sayisi / gecen dakika
 */
void olcumler_hesapla(const Sistem *s, Olcumler *m)
{
    int       i;
    long      uretici_islem = 0;       /* uretici tampon_ekle cagrisi sayisi */
    long      tuketici_islem = 0;      /* tuketici cikar + (varsa) ekle sayisi */
    long long uretici_bloke = 0;
    long long tuketici_bloke = 0;
    long long bekleme_toplam = 0;      /* elemanlarin tamponlarda gecirdigi toplam sure */

    memset(m, 0, sizeof(*m));
    m->gecen_sn = s->gecen_ms / 1000.0;

    /* Tampon bazli sayaclar */
    for (i = 0; i < s->tampon_sayisi; i++) {
        m->eklenen    += s->tamponlar[i].eklenen;
        m->cikarilan  += s->tamponlar[i].cikarilan;
        bekleme_toplam += s->tamponlar[i].toplam_bekleme_ms;
    }

    /* Is parcacigi bazli bloke sureler */
    for (i = 0; i < s->uretici_sayisi; i++) {
        uretici_islem += s->ureticiler[i].uretilen;
        uretici_bloke += s->ureticiler[i].bloke_ms;
    }
    for (i = 0; i < s->tuketici_sayisi; i++) {
        tuketici_islem += s->tuketiciler[i].tuketilen + s->tuketiciler[i].uretilen;
        tuketici_bloke += s->tuketiciler[i].bloke_ms;
    }

    m->verim_ekleme           = bol((double)m->eklenen,   m->gecen_sn);
    m->verim_tuketim          = bol((double)m->cikarilan, m->gecen_sn);
    m->ort_kuyruk_bekleme_ms  = bol((double)bekleme_toplam, (double)m->cikarilan);
    m->ort_bloke_uretici_ms   = bol((double)uretici_bloke,  (double)uretici_islem);
    m->ort_bloke_tuketici_ms  = bol((double)tuketici_bloke, (double)tuketici_islem);
    m->toplam_bloke_ms        = uretici_bloke + tuketici_bloke;
    m->cpu_yuzde              = 100.0 * bol((double)s->cpu_kullanim_ms, (double)s->gecen_ms);
    m->kilitlenme             = deadlock_count(&s->izleyici);
    m->kilitlenme_dakika      = bol(m->kilitlenme * 60.0, m->gecen_sn);
}

/* olcumler_yazdir: Olcumleri [OLCUM] satirlari olarak loglar. */
void olcumler_yazdir(const Sistem *s, Logger *logger)
{
    Olcumler m;

    olcumler_hesapla(s, &m);

    logger_log(logger, "OLCUM", "---------- PERFORMANS OLCUMLERI ----------");
    logger_log(logger, "OLCUM", "Gecen sure            : %.2f sn", m.gecen_sn);
    logger_log(logger, "OLCUM", "Verim (tuketim)       : %.1f eleman/sn  (toplam %ld)",
               m.verim_tuketim, m.cikarilan);
    logger_log(logger, "OLCUM", "Verim (ekleme)        : %.1f eleman/sn  (toplam %ld)",
               m.verim_ekleme, m.eklenen);
    logger_log(logger, "OLCUM", "Ort. kuyruk bekleme   : %.2f ms (elemanin tamponda kalma suresi)",
               m.ort_kuyruk_bekleme_ms);
    logger_log(logger, "OLCUM", "Ort. bloke (uretici)  : %.2f ms / islem", m.ort_bloke_uretici_ms);
    logger_log(logger, "OLCUM", "Ort. bloke (tuketici) : %.2f ms / islem", m.ort_bloke_tuketici_ms);
    logger_log(logger, "OLCUM", "Toplam bloke sure     : %lld ms (tum is parcaciklari)",
               m.toplam_bloke_ms);
    logger_log(logger, "OLCUM", "CPU kullanimi         : %%%.1f (tek cekirdege gore)", m.cpu_yuzde);
    logger_log(logger, "OLCUM", "Kilitlenme            : %d adet (dakikada %.1f)",
               m.kilitlenme, m.kilitlenme_dakika);
}
