#!/bin/sh
set -eu
# Run from openwrt after generating build/assets.inc. Keep SDK files outside the sources.
root=$PWD
work=$(mktemp -d)
cd "$work"
tc=openwrt-toolchain-24.10.8-x86-64_gcc-13.3.0_musl.Linux-x86_64
curl -fsSL --retry 3 "https://downloads.openwrt.org/releases/24.10.8/targets/x86/64/$tc.tar.zst" -o tc.tar.zst
echo '1f5a5bf8f2a47f04b6ea13f1d650d099bc8387b94a15fbbd284d136d21116294  tc.tar.zst' | sha256sum -c -
tar --zstd -xf tc.tar.zst
export STAGING_DIR="$work/$tc/staging_dir"
mkdir -p "$STAGING_DIR"
bin=$(find "$work/$tc" -name 'x86_64-openwrt-linux-musl-gcc' | head -1)
test -n "$bin"
export PATH="$(dirname "$bin"):$PATH"
export CC="$bin"
curl -fsSL --retry 3 https://github.com/libusb/libusb/releases/download/v1.0.27/libusb-1.0.27.tar.bz2 -o usb.tar.bz2
echo 'ffaa41d741a8a3bee244ac8e54a72ea05bf2879663c098c82fc5757853441575  usb.tar.bz2' | sha256sum -c -
tar -xf usb.tar.bz2
cd libusb-1.0.27
./configure --host=x86_64-openwrt-linux-musl --disable-udev --disable-static --disable-log
make -j2 -C libusb
cd "$root"
usb="$work/libusb-1.0.27/libusb"
gcc -std=c99 -Wall -Wextra -Werror -I"$usb" -Is1panel/src tests/usb_mock.c s1panel/src/usb.c -o build/usb-test
./build/usb-test
"$CC" -Os -s -std=c99 -Wall -Wextra -Werror -Ibuild -I"$usb" s1panel/src/*.c -L"$usb/.libs" -lusb-1.0 -o build/s1panel-test
cd build
file s1panel-test
readelf -l s1panel-test | grep ld-musl-x86_64
readelf -d s1panel-test | grep libusb-1.0.so.0
sha256sum s1panel-test > SHA256SUMS
