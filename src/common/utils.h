/*
 * utils.h - Ortak yardimci fonksiyonlar (zaman olcme ve bekleme)
 *
 * Windows sistem cagrilarini (Sleep, QueryPerformanceCounter ...) tek yerde
 * topluyoruz. Diger moduller sadece bekle_ms() ve simdi_ms() kullanir.
 */

#ifndef UTILS_H
#define UTILS_H

/* Program basinda bir kez cagrilir. Windows'ta sistem zamanlayicisini 1 ms
 * hassasiyete ayarlar (varsayilan ~15.6 ms; 10 ms'lik uyumalar bozulurdu). */
void utils_baslat(void);

/* Program sonunda cagrilir; utils_baslat'in ayarini geri alir. */
void utils_bitir(void);

/* Cagiran is parcacigini en az 'ms' milisaniye uyutur. */
void bekle_ms(int ms);

/* Sabit bir baslangictan beri gecen sureyi milisaniye olarak dondurur.
 * Sistem saati degisse bile geri gitmez; sure OLCMEK icin uygundur. */
long long simdi_ms(void);

/* Bu surecin (tum is parcaciklari toplami) harcadigi CPU zamanini ms olarak
 * dondurur. CPU kullanimi = CPU zamani farki / gecen gercek sure. */
long long cpu_ms(void);

#endif /* UTILS_H */
