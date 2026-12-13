cmake_minimum_required(VERSION 3.24)
project(Aftershock VERSION 0.1.0 LANGUAGES CXX)

option(AFTERSHOCK_BUILD_TESTS "Build the Aftershock test suite" ON)
option(AFTERSHOCK_BUILD_BENCHMARKS "Build the Aftershock benchmarks" ON)
option(AFTERSHOCK_ENABLE_IO_URING "Enable the io_uring backend on Linux" ON)
option(AFTERSHOCK_WERROR "Treat warnings as errors" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)

# ---------------------------------------------------------------------------
# Core library
# ---------------------------------------------------------------------------
add_library(aftershock
  src/core/operation.cpp
  src/sim/scheduler.cpp
  src/backend/sim_backend.cpp
  src/verify/verifier.cpp
  src/trace/trace.cpp
  src/report.cpp
  src/engine.cpp
)
add_library(Aftershock::aftershock ALIAS aftershock)

target_include_directories(aftershock PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:include>"
)
target_compile_features(aftershock PUBLIC cxx_std_20)
aftershock_set_warnings(aftershock)

# Native Linux backend. Only built on Linux with liburing available; the core
# framework and the simulator remain fully portable.
if(AFTERSHOCK_ENABLE_IO_URING AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(LIBURING QUIET liburing)
  endif()
  if(LIBURING_FOUND)
    target_sources(aftershock PRIVATE src/backend/io_uring_backend.cpp)
    target_compile_definitions(aftershock PUBLIC AFTERSHOCK_HAS_IO_URING=1)
    target_include_directories(aftershock PRIVATE ${LIBURING_INCLUDE_DIRS})
    target_link_libraries(aftershock PUBLIC ${LIBURING_LIBRARIES})
    message(STATUS "Aftershock: io_uring backend enabled (liburing found)")
  else()
    message(STATUS "Aftershock: io_uring backend disabled (liburing not found)")
  endif()
endif()

# ---------------------------------------------------------------------------
# Command line tool
# ---------------------------------------------------------------------------
add_executable(aftershock-cli tools/aftershock-cli/main.cpp)
target_link_libraries(aftershock-cli PRIVATE aftershock)
aftershock_set_warnings(aftershock-cli)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(AFTERSHOCK_BUILD_TESTS)
  enable_testing()
  include(FetchContent)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
  add_subdirectory(tests)
endif()

# ---------------------------------------------------------------------------
# Benchmarks
# ---------------------------------------------------------------------------
if(AFTERSHOCK_BUILD_BENCHMARKS)
  include(FetchContent)
  FetchContent_Declare(
    googlebenchmark
    URL https://github.com/google/benchmark/archive/refs/tags/v1.9.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googlebenchmark)
  add_subdirectory(benchmarks)
endif()
