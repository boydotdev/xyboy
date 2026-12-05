#!/bin/sh
set -eu
for patch in /patches/*.patch; do
    [ -f "$patch" ] || continue
    patch -d /src -p1 < "$patch"
done
mkdir -p /build/binutils /build/gcc
cd /build/binutils
/src/binutils-gdb/configure --target=bfin-elf --prefix=/opt/bfin --disable-nls --disable-werror --disable-gdb --disable-sim --disable-gprof
make -j2 all-binutils all-gas all-ld
make install-binutils install-gas install-ld
export PATH=/opt/bfin/bin:$PATH
cd /build/gcc
/src/gcc/configure --target=bfin-elf --prefix=/opt/bfin --enable-languages=c,c++ --without-headers --with-newlib --disable-bootstrap --disable-multilib --disable-nls --disable-shared --disable-threads --disable-libssp --disable-libquadmath --disable-libgomp --disable-libatomic --disable-libstdcxx --disable-werror
make -j2 all-gcc
make install-gcc
