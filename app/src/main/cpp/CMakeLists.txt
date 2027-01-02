cmake_minimum_required(VERSION 3.22.1)
project(wspo CXX)
set(CMAKE_CXX_STANDARD 17)

# The native instrument catalogue is regenerated when a new header is added or an
# implementation declares WSPO_INSTRUMENT_ID / WSPO_INSTRUMENT_ENGINE metadata.
include(engine/generate_instrument_catalog.cmake)

add_library(wspo SHARED jni.cpp)
target_compile_options(wspo PRIVATE -O2)
find_package(oboe REQUIRED CONFIG)
target_link_libraries(wspo oboe::oboe)
