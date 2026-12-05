cmake_minimum_required(VERSION 3.16)
project(raven_arbitrage LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Single-configuration generators (Makefiles, Ninja) default to Release.
# Multi-configuration generators (Visual Studio) ignore CMAKE_BUILD_TYPE:
# pass --config Release to the build and to ctest instead.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Library: the arbitrage search engine.
add_library(arb src/graph.cpp)
target_include_directories(arb PUBLIC include)
if(MSVC)
  target_compile_options(arb PRIVATE /W4)
else()
  target_compile_options(arb PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Unit and randomized tests (run by ctest).
add_executable(arb_tests tests/test_graph.cpp)
target_link_libraries(arb_tests PRIVATE arb)

# Benchmark (not run by ctest): cmake --build build --config Release --target arb_bench
add_executable(arb_bench benchmarks/bench_graph.cpp)
target_link_libraries(arb_bench PRIVATE arb)

enable_testing()
add_test(NAME graph_tests COMMAND arb_tests)
