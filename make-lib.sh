#!/bin/sh

set -e

cd "$(dirname "$0")"/libbluray

if [ "$1" = "clean" ]; then
    make clean
else
    autoreconf -vif
    ./configure --enable-examples=no
    make
fi
