cmake_minimum_required(VERSION 3.20)
project(AdaptiveChessEngine VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic -O3 -march=native -flto")
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -fsanitize=address,undefined")
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
endif()

option(BUILD_WASM "Build for WebAssembly with Emscripten" OFF)
option(BUILD_TESTS "Build unit tests" ON)
option(BUILD_UCI "Build UCI executable" ON)
option(BUILD_STORAGE "Build storage module (requires nlohmann/json)" OFF)

if(BUILD_WASM)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -s WASM=1 -s MODULARIZE=1 -s EXPORT_NAME=ChessEngine -s EXPORT_ES6=0 -s ALLOW_MEMORY_GROWTH=1 -s INITIAL_MEMORY=64MB -s MAXIMUM_MEMORY=512MB -s PTHREAD_POOL_SIZE=4 -pthread -s USE_PTHREADS=1")
    set(CMAKE_EXECUTABLE_SUFFIX ".js")
endif()

add_library(chess_core STATIC
    src/board/board.cpp
    src/board/bitboard.cpp
    src/board/fen.cpp
    src/movegen/movegen.cpp
    src/movegen/move.cpp
    src/search/search.cpp
    src/search/transposition.cpp
    src/evaluation/evaluate.cpp
    src/evaluation/nnue.cpp
    src/neural/network.cpp
    src/training/experience.cpp
    src/uci/uci.cpp
)

if(BUILD_STORAGE)
    target_sources(chess_core PRIVATE src/storage/storage.cpp)
endif()

target_include_directories(chess_core PUBLIC include)

if(BUILD_UCI)
    add_executable(adaptive-chess src/uci/main.cpp)
    target_link_libraries(adaptive-chess chess_core)
endif()

if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

install(TARGETS chess_core ARCHIVE DESTINATION lib)
install(TARGETS adaptive-chess RUNTIME DESTINATION bin)
install(DIRECTORY include/ DESTINATION include)