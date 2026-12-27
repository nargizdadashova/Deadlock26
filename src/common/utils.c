/*
 * utils.c - Ortak yardimci fonksiyonlarin gerceklemesi
 * Arayuz icin bkz. utils.h
 */

#include <windows.h>          /* Sleep, QueryPerformanceCounter, GetProcessTimes */
#include <mmsystem.h>         /* timeBeginPeriod (winmm kutuphanesi ile baglanir) */
#include "common/utils.h"

/* utils_baslat / utils_bitir: Windows zamanlayici hassasiyetini 1 ms yapar / geri alir. */
void utils_baslat(void)
{
    timeBeginPeriod(1);           /* Sleep() cozunurlugu: 15.6 ms -> 1 ms */
}

void utils_bitir(void)
{
    timeEndPeriod(1);
}

/* bekle_ms: Cagiran is parcacigini ms milisaniye uyutur (odevdeki sleep()). */
void bekle_ms(int ms)
{
    if (ms > 0) {
        Sleep((DWORD)ms);
    }
}

/* cpu_ms: Surecin o ana kadar harcadigi toplam CPU zamani (kullanici + cekirdek), ms. */
long long cpu_ms(void)
{
    FILETIME olusturma, bitis, cekirdek, kullanici;     /* 100 ns birimleri */
    ULARGE_INTEGER k, u;

    if (!GetProcessTimes(GetCurrentProcess(), &olusturma, &bitis, &cekirdek, &kullanici)) {
        return 0;
    }
    k.LowPart = cekirdek.dwLowDateTime;   k.HighPart = cekirdek.dwHighDateTime;
    u.LowPart = kullanici.dwLowDateTime;  u.HighPart = kullanici.dwHighDateTime;
    return (long long)((k.QuadPart + u.QuadPart) / 10000ULL);   /* 100 ns -> ms */
}

/* simdi_ms: Geri gitmeyen yuksek cozunurluklu sayactan okunan "su an", ms
 * (sure olcmek icin; GetTickCount64 ~15 ms adimlarla artar, yetersiz). */
long long simdi_ms(void)
{
    LARGE_INTEGER frekans, sayac;

    QueryPerformanceFrequency(&frekans);
    QueryPerformanceCounter(&sayac);
    return (long long)(sayac.QuadPart * 1000LL / frekans.QuadPart);
}
