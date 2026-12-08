#!/bin/sh
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)

export VCPKG_ROOT="${VCPKG_ROOT:-/root/vcpkg}"
BUILD_TYPE="${1:-Release}"

case "$BUILD_TYPE" in
  Release|Debug)
    ;;
  *)
    echo "Usage: $0 [Release|Debug]" >&2
    exit 1
    ;;
esac

BUILD_DIR="$SCRIPT_DIR/build/$BUILD_TYPE"

#rm -rf $BUILD_DIR

export VCPKG_INSTALLED_DIR="${VCPKG_INSTALLED_DIR:-$SCRIPT_DIR/vcpkg_installed}"

cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DVCPKG_INSTALLED_DIR="$VCPKG_INSTALLED_DIR" \
  -DENABLE_GOOGLE_TEST=OFF \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DVCPKG_TARGET_TRIPLET=x64-linux

cmake --build "$BUILD_DIR" --config "$BUILD_TYPE" --parallel "$(nproc)"

if [ "$BUILD_TYPE" = "Release" ]; then
  upx "$BUILD_DIR/pt-tool"
fi
