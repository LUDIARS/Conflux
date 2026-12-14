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

# Portus follows its main branch (.gitmodules: branch = main). Portus a3cf046 and earlier put the
# Augur includes of cpp/src/log/sink.cpp inside `#ifdef _WIN32`, so off Windows the contract
# wrapper in that file names ::augur without a declaration (fixed upstream in Portus PR #6).
# While the checked-out sink.cpp still has that shape, force the two headers into that one file.
# The check reads the source, so this turns itself off once the submodule moves past the fix.
set(_cf_portus_sink ${CMAKE_SOURCE_DIR}/lib/Portus/cpp/src/log/sink.cpp)
file(READ ${_cf_portus_sink} _cf_sink_src)
if(NOT WIN32 AND _cf_sink_src MATCHES "#ifdef _WIN32\n#include <share\.h>\n#include \"augur/contract_runtime\.hpp\"")
  set_source_files_properties(${_cf_portus_sink} TARGET_DIRECTORY portus PROPERTIES COMPILE_OPTIONS
    "--include=${CMAKE_SOURCE_DIR}/lib/Portus/cpp/src/paging/augur/contract_runtime.hpp;--include=${CMAKE_SOURCE_DIR}/lib/Portus/cpp/src/log/utf8_path.contract.hpp")
endif()
