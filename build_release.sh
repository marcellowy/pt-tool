#!/bin/sh
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)

#rm -rf build
mkdir -p build && cd build

# build
cmake .. -DENABLE_GOOGLE_TEST=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release --parallel "$(nproc)"
#cmake --build . --config Release --target unit_tests

upx $SCRIPT_DIR/build/pt-tool
# upx $SCRIPT_DIR/build/tests/unit_tests