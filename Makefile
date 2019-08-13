# make the libbluray first

bluray-dump : bluray_dump.o libbluray/.libs/libbluray.la
	libtool --mode=link gcc -static -g -O -o bluray-dump bluray_dump.o libbluray/.libs/libbluray.la
	rmdir .libs

bluray_dump.o : bluray_dump.c
	gcc -I libbluray/src -I libbluray/src/libbluray -g -O -c bluray_dump.c

.PHONY : clean
clean :
	-rm bluray_dump.o
