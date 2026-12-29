#!/bin/bash
# Installs everything `make` needs on Debian/Ubuntu.  Run as root.
#   68000: gcc-m68k-linux-gnu    Z80: sdcc    SH-2: binutils-sh-elf + a GCC 13 built for sh-elf
set -e
apt-get install -y gcc-m68k-linux-gnu binutils-sh-elf sdcc python3-numpy python3-pil \
  gcc-13-source libgmp-dev libmpfr-dev libmpc-dev flex bison texinfo build-essential
[ -x /opt/sh-elf/bin/sh-elf-gcc ] && exit 0
mkdir -p /opt/shbuild/build && cd /opt/shbuild
tar xf /usr/src/gcc-13/gcc-13*.tar.xz
SRC=$(ls -d /opt/shbuild/gcc-13*/ | head -1)
cd build
"$SRC/configure" --target=sh-elf --prefix=/opt/sh-elf --with-as=/usr/bin/sh-elf-as --with-ld=/usr/bin/sh-elf-ld \
  --enable-languages=c --without-headers --with-newlib --disable-nls --disable-shared --disable-threads \
  --disable-libssp --disable-libgomp --disable-libquadmath --disable-libatomic --disable-lto --disable-multilib \
  --with-cpu=m2 --with-endian=big --disable-bootstrap MAKEINFO=true
make -j"$(nproc)" all-gcc all-target-libgcc MAKEINFO=true
make install-gcc install-target-libgcc MAKEINFO=true
