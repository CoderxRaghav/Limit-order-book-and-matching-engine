cmake_minimum_required(VERSION 3.16)
project(order_book LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)

FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(googlebenchmark
  URL https://github.com/google/benchmark/archive/refs/tags/v1.8.3.zip)
FetchContent_MakeAvailable(googlebenchmark)

add_library(lob src/order_book.cpp)
target_include_directories(lob PUBLIC include)
target_compile_options(lob PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_executable(lob_tests
  tests/order_book_test.cpp
  tests/matching_test.cpp
  tests/fuzz_test.cpp)
target_link_libraries(lob_tests PRIVATE lob GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(lob_tests)

add_executable(lob_bench bench/order_book_bench.cpp)
target_link_libraries(lob_bench PRIVATE lob benchmark::benchmark)

add_executable(lob_latency bench/latency_main.cpp)
target_link_libraries(lob_latency PRIVATE lob)