# Pinned single-header dependencies. Each is downloaded once into the build tree and checked
# against its sha256; set CONFLUX_THIRDPARTY_DIR to a folder holding the same three headers
# (nlohmann/json.hpp, httplib.h, doctest/doctest.h) to build offline.

set(CONFLUX_THIRDPARTY_DIR "" CACHE PATH "Folder with pre-downloaded third-party headers (offline build)")
set(_cf_tp ${CMAKE_BINARY_DIR}/_thirdparty/include)

function(conflux_fetch_header url sha256 relpath)
  set(dest ${_cf_tp}/${relpath})
  if(CONFLUX_THIRDPARTY_DIR AND EXISTS ${CONFLUX_THIRDPARTY_DIR}/${relpath})
    configure_file(${CONFLUX_THIRDPARTY_DIR}/${relpath} ${dest} COPYONLY)
  elseif(NOT EXISTS ${dest})
    message(STATUS "Downloading ${url}")
    file(DOWNLOAD ${url} ${dest} EXPECTED_HASH SHA256=${sha256} TLS_VERIFY ON STATUS st)
    list(GET st 0 code)
    if(NOT code EQUAL 0)
      message(FATAL_ERROR "Download failed: ${url} ${st}")
    endif()
  endif()
  file(SHA256 ${dest} actual)
  if(NOT actual STREQUAL sha256)
    message(FATAL_ERROR "${relpath}: sha256 mismatch (${actual})")
  endif()
endfunction()

conflux_fetch_header(
  https://github.com/nlohmann/json/releases/download/v3.12.0/json.hpp
  aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63
  nlohmann/json.hpp)
conflux_fetch_header(
  https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.26.0/httplib.h
  4a42da28ce477d06f53942c172197d3b83b4fe42b7e37b8af78c70e063c06da7
  httplib.h)
conflux_fetch_header(
  https://raw.githubusercontent.com/doctest/doctest/v2.4.12/doctest/doctest.h
  94029a7d32da24a56249658147dbd2b33ff0b9ed665295cbbaf19aafff5b0ced
  doctest/doctest.h)

add_library(conflux_thirdparty INTERFACE)
target_include_directories(conflux_thirdparty SYSTEM INTERFACE ${_cf_tp})
add_library(conflux_doctest INTERFACE)
target_include_directories(conflux_doctest SYSTEM INTERFACE ${_cf_tp})
