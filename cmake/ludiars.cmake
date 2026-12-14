# LUDIARS libraries, as git submodules (`git submodule update --init`):
#   lib/Lorica  — hardening (lorica_harden_target), Lorica::boundary
#   lib/Portus  — C++ edition in lib/Portus/cpp (portus::portus). Needs OpenSSL 3.x dev files.
# Nothing is fetched at build time. By default the Lorica submodule is built in-tree; set
# CONFLUX_SYSTEM_LORICA=ON to use an installed Lorica package instead.

option(CONFLUX_SYSTEM_LORICA "Use an installed Lorica CMake package instead of lib/Lorica" OFF)
if(CONFLUX_SYSTEM_LORICA)
  find_package(Lorica 0.1 CONFIG REQUIRED)
else()
  # Never probe with find_package here: the redirect below would answer it on the next
  # configure and the in-tree Lorica (and lorica_harden_target) would be skipped.
  if(NOT EXISTS ${CMAKE_SOURCE_DIR}/lib/Lorica/CMakeLists.txt)
    message(FATAL_ERROR "lib/Lorica is missing: run `git submodule update --init`")
  endif()
  add_subdirectory(${CMAKE_SOURCE_DIR}/lib/Lorica ${CMAKE_BINARY_DIR}/_lorica EXCLUDE_FROM_ALL)
  # Portus asks for find_package(Lorica 0.1 CONFIG REQUIRED); answer it with the in-tree targets.
  set(_cf_redirect ${CMAKE_BINARY_DIR}/_find_package_redirects)
  file(WRITE ${_cf_redirect}/lorica-config.cmake "set(Lorica_FOUND TRUE)\n")
  file(WRITE ${_cf_redirect}/lorica-config-version.cmake
       "set(PACKAGE_VERSION 0.1.0)\nset(PACKAGE_VERSION_COMPATIBLE TRUE)\nif(PACKAGE_FIND_VERSION VERSION_EQUAL PACKAGE_VERSION)\n  set(PACKAGE_VERSION_EXACT TRUE)\nendif()\n")
  set(CMAKE_FIND_PACKAGE_REDIRECTS_DIR ${_cf_redirect})
endif()

if(NOT EXISTS ${CMAKE_SOURCE_DIR}/lib/Portus/cpp/CMakeLists.txt)
  message(FATAL_ERROR "lib/Portus is missing: run `git submodule update --init`")
endif()
set(PORTUS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(PORTUS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_SOURCE_DIR}/lib/Portus/cpp ${CMAKE_BINARY_DIR}/_portus EXCLUDE_FROM_ALL)

# Portus 6eacf37 trips MSVC deprecation warnings (getenv / sscanf / u8path) that Lorica's
# hardening turns into errors. Upstream fixed them in 05db79e, but that commit (and main up to
# a3cf046) does not build on Linux. Until a Portus commit builds on both, silence exactly those
# deprecations for the portus target only. Remove this when the pin moves past the fix.
if(MSVC)
  target_compile_definitions(portus PRIVATE _CRT_SECURE_NO_WARNINGS _SILENCE_CXX20_U8PATH_DEPRECATION_WARNING)
endif()
