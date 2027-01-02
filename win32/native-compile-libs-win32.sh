#!/bin/bash

SDL_SRC=SDL2-2.32.10
SDL_URL="https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz"
IMAGE_SRC=SDL_image-ceb43e7ab3b9f8b50527d1b3a7f66e7ea2891186
IMAGE_URL="https://github.com/libsdl-org/SDL_image/archive/ceb43e7ab3b9f8b50527d1b3a7f66e7ea2891186.tar.gz"  # 2.8.12 + a bit
TTF_SRC=SDL_ttf-877e38c50888b153c394dbf44a2411bbf59084be
TTF_URL="https://github.com/libsdl-org/SDL_ttf/archive/877e38c50888b153c394dbf44a2411bbf59084be.tar.gz"  # 2.24.0 + a bit

# IMPORTANT: dynapi has to be disabled in SDL2-*/src/dynapi/SDL_dynapi.h, see sed -i below.
#            loadso is now required for hardware renderers

ARCH=$(gcc -dumpmachine | sed "s/-.*$//")
OUTPUT_FLAGS="--enable-static --disable-shared" # --with-gnu-ld"
# TODO: decide what to do with webp
IMAGE_FEATURE_FLAGS="--disable-sdltest --disable-stb-image --enable-bmp --enable-gif --enable-jpg --enable-png --disable-avif --disable-jpg-shared --disable-save-jpg --disable-jxl --disable-jxl-shared --disable-lbm --disable-pcx --disable-png-shared --disable-save-png --disable-pnm --disable-svg --disable-tga --disable-tif --disable-tif-shared --disable-xcf --disable-xpm --disable-xv --disable-qoi"
TTF_FEATURE_FLAGS="--disable-sdltest --disable-freetypetest"
SDL_FEATURE_FLAGS="--disable-alsatest --disable-esdtest --disable-audio --disable-joystick --disable-haptic --disable-sensor --disable-power --disable-filesystem --disable-cpuinfo --disable-jack --disable-esd --disable-pipewire --disable-pulseaudio --disable-arts --disable-nas --disable-sndio --disable-fusionsound --disable-diskaudio --disable-dummyaudio --disable-libsamplerate --disable-libudev"
#RELEASE_FLAGS="-ffunction-sections -fdata-sections -Wl,--gc-sections -Os -s"
#RELEASE_FLAGS="-ffunction-sections -fdata-sections -Os"  # TODO: reintroduce those?

build() {
    [ -z "$2" ] && exit 1
    SRC="$1"
    TARGET="$3"
    FEATURE_FLAGS="$4"
    BUILD="build/$TARGET/$2"

    if [ -f "$BUILD/.version" ] && [ "$(cat "$BUILD/.version")" == "$1" ]; then
        echo "Skipping build $2 on $ARCH, $1 already built"
        return 0
    fi

    echo "Building $2 on $ARCH"
    CONFIGURE_FLAGS="$OUTPUT_FLAGS $FEATURE_FLAGS"
    echo "$SRC -> $BUILD"
    if [ -d "$BUILD" ]; then rm -R "$BUILD" ; fi
    mkdir -p "$BUILD"
    (
      cd "$BUILD" || exit 1
      # shellcheck disable=SC2086
      "../../../$SRC/configure" $CONFIGURE_FLAGS
      make -j4
      echo "$1" > ".version"
    )
}

# Download missing sources
if [ ! -d $SDL_SRC ]; then
    wget "$SDL_URL" -O- | tar -xzv
    # disable dynapi
    sed -i 's/#define SDL_DYNAMIC_API 1$/#define SDL_DYNAMIC_API 0/' "$SDL_SRC/src/dynapi/SDL_dynapi.h"
fi
if [ ! -d $IMAGE_SRC ]; then
    wget "$IMAGE_URL" -O- | tar -xzv
    (
      cd "$IMAGE_SRC" || exit 1
      ./external/download.sh
      autoreconf -f -i  # for whatever reason this seems to be required
    )
fi
if [ ! -d "$TTF_SRC" ]; then
    wget "$TTF_URL" -O- | tar -xzv
    (
      cd "$TTF_SRC" || exit 1
      ./external/download.sh
    )
fi

build "$SDL_SRC" "sdl" "$ARCH" "$SDL_FEATURE_FLAGS"
build "$IMAGE_SRC" "sdl2_image" "$ARCH" "$IMAGE_FEATURE_FLAGS"
build "$TTF_SRC" "sdl2_ttf" "$ARCH" "$TTF_FEATURE_FLAGS"

DST="../win32-lib/$ARCH"
BUILD="build/$ARCH"
echo "$BUILD/... -> $DST"
mkdir -p "$DST/include/SDL2"
mkdir -p "$DST/lib"
cp "$SDL_SRC"/include/*  "$DST/include/SDL2/"
cp "$IMAGE_SRC"/include/*  "$DST/include/SDL2/"
cp "$TTF_SRC"/*.h  "$DST/include/SDL2/"
cp "$BUILD"/sdl/include/* "$DST/include/SDL2/"
cp "$BUILD"/sdl/build/.libs/* "$DST/lib/"
cp "$BUILD"/sdl/build/*.la "$DST/lib/"
cp "$BUILD"/sdl2_image/.libs/* "$DST/lib/"
cp "$BUILD"/sdl2_image/*.la "$DST/lib/"
cp "$BUILD"/sdl2_ttf/.libs/* "$DST/lib/"
cp "$BUILD"/sdl2_ttf/*.la "$DST/lib/"
ls "$DST"/*
