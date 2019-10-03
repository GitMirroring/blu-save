# Building

Get and build libbluray first
```
$ git clone https://code.videolan.org/videolan/libbluray.git
$ cd libbluray
$ ./bootstrap # and install dependency it needs
$ ./configure
$ make # see if it works
$ cd ..
```
after that you can build blu-save with just
```
$ make
```

# Note

Needed changes haven't get released in libbluray [yet](https://code.videolan.org/videolan/libbluray/merge_requests/11), so you need to build from source.
