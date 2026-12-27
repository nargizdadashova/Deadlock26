DEADLOCK26
# Üretici–Tüketici Sistemi ve Kilitlenme Tespiti

İşletim Sistemleri dönem projesi — Sakarya Üniversitesi, 2026-2027 Güz

Üretici ve tüketici iş parçacıkları ortak tamponlar üzerinden veri alışverişi yapar.
Kilitlenme olursa program bunu tespit edip gösterir, sonunda performans ölçümlerini yazar.

## Çalıştırma

```
make
```

Program derlenir ve 5 deney sırayla çalışır (her biri 60 sn).
Çıktılar `ciktilar\` klasörüne kaydedilir.

Tek bir deney için: `bin\main.exe configs\deney3.txt`

Gereken: Windows ve MSYS2 UCRT64 (gcc, make).

## Klasörler

- `src/` — kaynak kodlar
- `configs/` — deney dosyaları
- `ciktilar/` — deney çıktıları
- `docs/REPORT.pdf` — rapor
