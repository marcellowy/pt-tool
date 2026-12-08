#!/bin/sh
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)

#rm -rf build_debug
mkdir -p build_debug && cd build_debug

# build
cmake .. -DENABLE_GOOGLE_TEST=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build . --config Debug --parallel "$(nproc)"
#cmake --build . --config Debug --target unit_tests

# upx $SCRIPT_DIR/build/pt-tool
# upx $SCRIPT_DIR/build/tests/unit_tests