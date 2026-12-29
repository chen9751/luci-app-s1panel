#!/bin/sh
set -eu
# Run from openwrt after generating build/assets.inc. Keep SDK files outside the sources.
root=$PWD
work=$(mktemp -d)
cd "$work"
tc=openwrt-sdk-24.10.8-x86-64_gcc-13.3.0_musl.Linux-x86_64
curl -fsSL --retry 3 "https://downloads.openwrt.org/releases/24.10.8/targets/x86/64/$tc.tar.zst" -o tc.tar.zst
echo 'ac4a0405d2eea821b06f93c14ba13ffa90ad0457648903df7dde02570027ab21  tc.tar.zst' | sha256sum -c -
tar --zstd -xf tc.tar.zst
export STAGING_DIR="$work/$tc/staging_dir"
mkdir -p "$STAGING_DIR"
bin=$(find "$STAGING_DIR" -name 'x86_64-openwrt-linux-musl-gcc' | head -1)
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
cd "$work"
curl -fsSL --retry 3 https://s3.amazonaws.com/json-c_releases/releases/json-c-0.18-nodoc.tar.gz -o json.tar.gz
echo '602cdefc1d2aab8318fc0814b7ce7d59e72514d4276ca3eff92f35f86cf1c160  json.tar.gz' | sha256sum -c -
mkdir json
tar -xf json.tar.gz --strip-components=1 -C json
cmake -S json -B json-build -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
    -DCMAKE_C_COMPILER="$CC" -DCMAKE_INSTALL_PREFIX="$work/stage" -DCMAKE_INSTALL_LIBDIR=lib \
    -DDISABLE_EXTRA_LIBS=ON -DBUILD_SHARED_LIBS=ON -DBUILD_STATIC_LIBS=ON -DBUILD_TESTING=OFF
cmake --build json-build --parallel 2
cmake --install json-build
cd "$root"
# Execute the target parser on the x86_64 runner with musl and the SDK's
# pinned json-c. Only this regression test uses static linking.
"$CC" -static -std=c99 -Wall -Wextra -Werror -DSDK_JSON_C_018 \
    -I"$work/stage/include" -Is1panel/service tests/weather.c s1panel/service/weather.c \
    "$work/stage/lib/libjson-c.a" -lm -o build/weather-musl
./build/weather-musl
"$CC" -Os -s -std=c99 -Wall -Wextra -Werror -Ibuild -I"$usb" -I"$work/stage/include" -Is1panel/src \
    s1panel/src/lcd.c s1panel/src/usb.c s1panel/src/ui.c s1panel/service/*.c \
    -L"$usb/.libs" -L"$work/stage/lib" -lusb-1.0 -ljson-c -o build/s1panel
readelf -l build/s1panel | grep ld-musl-x86_64
readelf -d build/s1panel | grep NEEDED
export IPKG_BUILD="$work/$tc/scripts/ipkg-build"
sh tests/package.sh
