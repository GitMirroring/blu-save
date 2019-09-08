# make the libbluray first
CXX = gcc
CXXFLAGS = -g -O2 -pedantic -Wall
LIBBR_DIR = libbluray
LIBBR_H = -I ${LIBBR_DIR}/src -I ${LIBBR_DIR}/src/libbluray
LIBBR_L = -lxml2 -lfontconfig -lfreetype -ldl -lpthread
GTKLIB_H = `pkg-config --cflags gtk+-3.0`
GTKLIB_L = `pkg-config --libs gtk+-3.0`

bluray-dump : bluray_dump.c ${LIBBR_DIR}/.libs/libbluray.a
	${CXX} ${CXXFLAGS} ${LIBBR_H} -o $@ $^ ${LIBBR_L}

bluray-dump-gui : bluray-dump-gui.c ${LIBBR_DIR}/.libs/libbluray.a
	${CXX} ${CXXFLAGS} -rdynamic ${LIBBR_H} ${GTKLIB_H} -o $@ $^ ${LIBBR_L} ${GTKLIB_L}

${LIBBR_DIR}/.libs/libbluray.a : ${LIBBR_DIR}/.git
	./make-lib.sh

.PHONY : clean gui
clean :
	-rm bluray-dump bluray-dump-gui
	-./make-lib.sh clean

gui : bluray-dump-gui
