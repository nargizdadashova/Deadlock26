# Uretici-Tuketici projesi Makefile'i (Windows / MinGW-w64)
#
# Kullanim:
#   make           -> derler, sonra 5 deneyi sirayla calistirir (her biri 60 sn)
#                     ve her deneyin terminal ciktisini ciktilar\deneyN.txt'ye tasir
#   make derle     -> sadece derler (bin\main.exe olusur)
#   make temizle   -> lib/ ve bin/ icindeki uretilen dosyalari siler
#
# Tek bir deneyi elle calistirmak icin:  bin\main.exe configs\deney3.txt

CC     = gcc
CFLAGS = -Wall -Wextra -pthread -I ./src/
LDLIBS = -lwinmm

hepsi: derle calistir

derle:
	$(CC) $(CFLAGS) -o ./lib/utils.o -c ./src/common/utils.c
	$(CC) $(CFLAGS) -o ./lib/logger.o -c ./src/common/logger.c
	$(CC) $(CFLAGS) -o ./lib/deadlock.o -c ./src/deadlock.c
	$(CC) $(CFLAGS) -o ./lib/tampon.o -c ./src/tampon.c
	$(CC) $(CFLAGS) -o ./lib/config.o -c ./src/config.c
	$(CC) $(CFLAGS) -o ./lib/uretici.o -c ./src/uretici.c
	$(CC) $(CFLAGS) -o ./lib/tuketici.o -c ./src/tuketici.c
	$(CC) $(CFLAGS) -o ./lib/sistem.o -c ./src/sistem.c
	$(CC) $(CFLAGS) -o ./lib/olcumler.o -c ./src/olcumler.c
	$(CC) $(CFLAGS) -o ./bin/main.exe ./lib/utils.o ./lib/logger.o ./lib/deadlock.o ./lib/tampon.o ./lib/config.o ./lib/uretici.o ./lib/tuketici.o ./lib/sistem.o ./lib/olcumler.o ./src/main.c $(LDLIBS)

# Program her calismada ciktisini cikti.txt'ye yazar; her deneyden sonra bu
# dosya ciktilar\ klasorune deney adiyla tasinir (bir sonraki deney ezmesin diye).
calistir:
	-mkdir ciktilar 2>nul
	bin\main.exe configs\deney1.txt
	move /Y cikti.txt ciktilar\deney1.txt
	bin\main.exe configs\deney2.txt
	move /Y cikti.txt ciktilar\deney2.txt
	bin\main.exe configs\deney3.txt
	move /Y cikti.txt ciktilar\deney3.txt
	bin\main.exe configs\deney4.txt
	move /Y cikti.txt ciktilar\deney4.txt
	bin\main.exe configs\deney5.txt
	move /Y cikti.txt ciktilar\deney5.txt

temizle:
	-del /Q /F lib\*.o bin\*.exe 2>nul
