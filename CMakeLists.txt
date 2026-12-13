cmake_minimum_required(VERSION 3.24)
project(conflux LANGUAGES CXX)

# Conflux (Cf) — CDGD flow workspace. C++20, built with CMake.
# LUDIARS libraries are git submodules pinned in lib/ (cmake/ludiars.cmake):
#   Portus (C++ edition) — HTTP/1.1 server and the HTTP(S) client used for Cc,
#   Lorica — target hardening.
# Third-party code is header-only and fetched pinned by sha256 (cmake/deps.cmake):
# nlohmann/json (state document / API bodies), doctest (tests only).

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CONFLUX_BUILD_TESTS "Build the doctest suite" ON)
option(CONFLUX_WERROR "Treat warnings as errors" OFF)

include(cmake/deps.cmake)
include(cmake/ludiars.cmake)

if(MSVC)
  set(CONFLUX_WARNINGS /W4 /utf-8 /permissive- /Zc:__cplusplus)
  if(CONFLUX_WERROR)
    list(APPEND CONFLUX_WARNINGS /WX)
  endif()
else()
  set(CONFLUX_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor)
  if(CONFLUX_WERROR)
    list(APPEND CONFLUX_WARNINGS -Werror)
  endif()
endif()

# Everything under src/ except the composition root is the core library, so tests link the
# same code the service runs. New files are picked up without editing this list.
file(GLOB_RECURSE CONFLUX_CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
list(REMOVE_ITEM CONFLUX_CORE_SOURCES ${CMAKE_SOURCE_DIR}/src/main.cpp)

add_library(conflux_core STATIC ${CONFLUX_CORE_SOURCES})
target_include_directories(conflux_core PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR})
target_link_libraries(conflux_core PUBLIC conflux_thirdparty portus::portus)
target_compile_options(conflux_core PRIVATE ${CONFLUX_WARNINGS})
find_package(Threads REQUIRED)
target_link_libraries(conflux_core PUBLIC Threads::Threads)
if(WIN32)
  target_link_libraries(conflux_core PUBLIC ws2_32)
  target_compile_definitions(conflux_core PUBLIC _WIN32_WINNT=0x0A00 NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

add_executable(conflux ${CMAKE_SOURCE_DIR}/src/main.cpp)
# Excubitor starts `bin/conflux` from the checkout (excubitor.catalog.yaml), whatever the
# generator: single- and multi-config builds both place the binary there.
set_target_properties(conflux PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
foreach(cfg Debug Release RelWithDebInfo MinSizeRel)
  string(TOUPPER ${cfg} CFG)
  set_target_properties(conflux PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${CFG} ${CMAKE_SOURCE_DIR}/bin)
endforeach()
target_link_libraries(conflux PRIVATE conflux_core)
target_compile_options(conflux PRIVATE ${CONFLUX_WARNINGS})
lorica_harden_target(conflux_core)
lorica_harden_target(conflux)

if(CONFLUX_BUILD_TESTS)
  enable_testing()
  file(GLOB_RECURSE CONFLUX_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/*.cpp)
  add_executable(conflux_tests ${CONFLUX_TEST_SOURCES})
  target_include_directories(conflux_tests PRIVATE ${CMAKE_SOURCE_DIR}/tests)
  target_link_libraries(conflux_tests PRIVATE conflux_core conflux_doctest)
  target_compile_options(conflux_tests PRIVATE ${CONFLUX_WARNINGS})
  lorica_harden_target(conflux_tests)
  add_test(NAME conflux_tests COMMAND conflux_tests)
endif()
