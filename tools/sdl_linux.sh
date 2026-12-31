#!/bin/sh
# Builds SDL3 for tools/linux.cmake: ext/sdl3_linux. Needs its source in ext/src, Debian's i386 headers in ext/sysroot and pkgconf in ext/tools.
cd "$(dirname "$0")/.." || exit 1
W=$(pwd -W 2>/dev/null || pwd); S="$W/ext/sysroot"; I="-isystem $S/usr/include -isystem $S/usr/include/i386-linux-gnu"
export PKG_CONFIG_DONT_DEFINE_PREFIX=1 PKG_CONFIG_SYSROOT_DIR="$S" PKG_CONFIG_LIBDIR="$S/usr/lib/i386-linux-gnu/pkgconfig;$S/usr/share/pkgconfig"
sed -i "s|^  sdl_compile_definitions(PRIVATE \"_TIME_BITS=64\")|  # no 64-bit clock: C libraries before 2.34 lack it|" ext/src/SDL3-3.4.22/CMakeLists.txt
[ -f build_sdl/build.ninja ] || cmake -G Ninja -S ext/src/SDL3-3.4.22 -B build_sdl -DCMAKE_TOOLCHAIN_FILE="$W/tools/linux.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$W/ext/sdl3_linux" \
    -DCMAKE_C_FLAGS="$I" -DCMAKE_FIND_ROOT_PATH="$S" -DCMAKE_PREFIX_PATH="$S/usr" -DCMAKE_LIBRARY_ARCHITECTURE=i386-linux-gnu -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
    -DPKG_CONFIG_EXECUTABLE="$W/$(find ext/tools/pkgconf -name 'pkg*.exe' | grep -v /bin/ | head -1)" \
    -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_WAYLAND=OFF -DSDL_PIPEWIRE=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_CAMERA=OFF -DSDL_GPU=OFF -DSDL_VULKAN=OFF \
    -DSDL_KMSDRM=OFF -DSDL_IBUS=OFF -DSDL_LIBURING=OFF -DSDL_FRIBIDI=OFF -DSDL_LIBTHAI=OFF -DSDL_HIDAPI_LIBUSB=OFF || exit 1
# Windows has no links, so cmake finds libX11.so where a Linux PC has libX11.so.6: the names the libraries themselves carry
H=build_sdl/include-config-release/build_config/SDL_build_config.h
for l in $(grep -oE '"lib[A-Za-z0-9_-]+\.so"' $H | tr -d '"' | sort -u); do
    n=$(llvm-readelf -d "$S/usr/lib/i386-linux-gnu/$l" | sed -n 's/.*soname: \[\(.*\)\].*/\1/p'); [ -n "$n" ] || { echo "no name in $l"; exit 1; }
    sed -i "s/\"$l\"/\"$n\"/" $H
done
ninja -C build_sdl install
