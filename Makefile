# make the libbluray first
CXX = gcc
CXXFLAGS = -g -O2 -pedantic -Wall
LIBBR_DIR = libbluray
LIBBR_H = -I ${LIBBR_DIR}/src -I ${LIBBR_DIR}/src/libbluray
LIBBR_L = -lxml2 -lfontconfig -lfreetype -ldl -lpthread
GTKLIB_H = `pkg-config --cflags gtk+-3.0`
GTKLIB_L = `pkg-config --libs gtk+-3.0`

blu-save : blu_save.c ${LIBBR_DIR}/.libs/libbluray.a
	${CXX} ${CXXFLAGS} ${LIBBR_H} -o $@ $^ ${LIBBR_L}

blu-save-gtk : blu_save_gtk.c ${LIBBR_DIR}/.libs/libbluray.a
	${CXX} ${CXXFLAGS} -rdynamic ${LIBBR_H} ${GTKLIB_H} -o $@ $^ ${LIBBR_L} ${GTKLIB_L}

${LIBBR_DIR}/.libs/libbluray.a : ${LIBBR_DIR}/.git
	./make-lib.sh

.PHONY : clean cli gui

clean :
	#-./make-lib.sh clean
	-rm blu-save{,-gtk}

cli : blu-save
gui : blu-save-gtk
