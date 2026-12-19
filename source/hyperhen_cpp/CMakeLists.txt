cmake_minimum_required(VERSION 3.16)
project(hyperhen_cpp VERSION 0.9.6 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(LLAMA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/llama.cpp" CACHE PATH "Path to llama.cpp")

add_library(hyperhen_cpp STATIC
    src/hyperhen_bridge.cpp
    src/hyperhen_subsystems.cpp
)

target_include_directories(hyperhen_cpp
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include/third_party"
        "${LLAMA_DIR}/include"
        "${LLAMA_DIR}/ggml/include"
)

target_compile_definitions(hyperhen_cpp
    PUBLIC
        HYPERHEN_VERSION="0.9.6"
        HYPERHEN_KERNEL_HV_ENABLED=1
)

target_compile_options(hyperhen_cpp PRIVATE
    -O3
    -march=znver2
    -mtune=znver2
    -mavx2
    -mfma
    -mf16c
    -Wall
    -Wextra
    -fno-exceptions
    -fno-rtti
)

target_link_libraries(hyperhen_cpp PUBLIC
    SceAudioOut
    ScePad
    SceUserService
    pthread
)
