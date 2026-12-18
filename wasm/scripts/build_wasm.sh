#!/bin/bash
set -e

EMSCRIPTEN_ROOT="${EMSCRIPTEN_ROOT:-/opt/emscripten}"
source "$EMSCRIPTEN_ROOT/emsdk_env.sh" 2>/dev/null || true

BUILD_DIR="$(dirname "$0")/../build"
mkdir -p "$BUILD_DIR"

cd "$BUILD_DIR"

emcmake cmake ../.. \
    -DBUILD_WASM=ON \
    -DBUILD_TESTS=OFF \
    -DBUILD_UCI=OFF \
    -DCMAKE_BUILD_TYPE=Release

emmake make -j$(nproc) chess_core

emcc -O3 -s WASM=1 \
    -s MODULARIZE=1 \
    -s EXPORT_NAME=ChessEngine \
    -s EXPORT_ES6=0 \
    -s ALLOW_MEMORY_GROWTH=1 \
    -s INITIAL_MEMORY=64MB \
    -s MAXIMUM_MEMORY=512MB \
    -s USE_PTHREADS=1 \
    -s PTHREAD_POOL_SIZE=4 \
    -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap","HEAPU8","HEAP32","HEAPF32"]' \
    -s EXPORTED_FUNCTIONS='["_malloc","_free"]' \
    -I../../engine/include \
    ../../wasm/bindings/chess_engine.cpp \
    libchess_core.a \
    -o chess_engine.js \
    --pre-js ../../wasm/bindings/pre.js \
    --post-js ../../wasm/bindings/post.js

cp chess_engine.js chess_engine.wasm ../../frontend/public/
echo "Build complete: chess_engine.js and chess_engine.wasm copied to frontend/public/"