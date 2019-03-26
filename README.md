
# Building

Get and build libbluray first
```
$ git clone https://code.videolan.org/tleydxdy/libbluray.git
$ cd libbluray/contrib
$ git clone https://code.videolan.org/videolan/libudfread.git
$ cd ..
$ ./bootstrap # and install dependency it needs
$ ./configure
$ make
$ cd ..
```
and build the program with just
```
$ make
```
