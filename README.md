# Cloning

Get the submodules as well
```
* git clone --recurse-submodules https://git.uwaterloo.ca/y2497li/bluray-dump.git
```

# Building

Get and build libbluray first
```
$ cd libbluray
$ ./bootstrap # and install dependency it needs
$ ./configure
$ make
$ cd ..
```
and build the program with just
```
$ make
```
