# CMake cross-compilation toolchain file for WebAssembly (wasm32/wasm64, WASI and bare-metal).
#
#   cmake -S . -B build/wasm32-wasip1 -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/ycxx-wasm-toolchain.cmake \
#         -DYCXX_WASM_TARGET=wasm32-wasip1 \
#         [-DYCXX_WASI_SYSROOT=/path/to/wasi-sysroot] \
#         [-DYCXX_WASI_BUILTINS=/path/to/libclang_rt.builtins.a]
#
# Supported YCXX_WASM_TARGET values:
#   wasm32-wasip1, wasm64-wasip1, wasm32-unknown-unknown, wasm64-unknown-unknown
#   (deprecated -wasi aliases such as wasm32-wasi, wasm64-wasi, wasm32-unknown-wasi, and
#   wasm64-unknown-wasi are accepted and canonicalized to -wasip1 for the compiler target).
#
# Cache / environment variables:
#   YCXX_WASM_TARGET   Target triple (env: YCXX_WASM_TARGET; default: wasm32-wasip1).
#   YCXX_WASI_SYSROOT  Path to wasi-sysroot (env: YCXX_WASI_SYSROOT or WASI_SYSROOT; optional).
#   YCXX_WASI_BUILTINS Path to libclang_rt.builtins.a when host Clang's resource directory does
#                      not ship Wasm compiler-rt builtins (env: YCXX_WASI_BUILTINS; optional).
#   YCXX_LLVM_MAJOR    Preferred LLVM/Clang major version for host tool lookup (default: 23).
include_guard(GLOBAL)

if(NOT DEFINED YCXX_WASM_TARGET)
  if(DEFINED ENV{YCXX_WASM_TARGET} AND NOT "$ENV{YCXX_WASM_TARGET}" STREQUAL "")
    set(_ycxx_wasm_target_default "$ENV{YCXX_WASM_TARGET}")
  else()
    set(_ycxx_wasm_target_default "wasm32-wasip1")
  endif()
  set(YCXX_WASM_TARGET "${_ycxx_wasm_target_default}" CACHE STRING
      "WebAssembly target triple (wasm32-wasip1, wasm64-wasip1, wasm32-unknown-unknown, wasm64-unknown-unknown)")
endif()
set_property(CACHE YCXX_WASM_TARGET PROPERTY STRINGS
             wasm32-wasip1 wasm64-wasip1 wasm32-unknown-unknown wasm64-unknown-unknown wasm32-wasi wasm64-wasi)

if(NOT DEFINED YCXX_WASI_SYSROOT)
  if(DEFINED ENV{YCXX_WASI_SYSROOT} AND NOT "$ENV{YCXX_WASI_SYSROOT}" STREQUAL "")
    set(_ycxx_wasi_sysroot_default "$ENV{YCXX_WASI_SYSROOT}")
  elseif(YCXX_WASM_TARGET MATCHES "^wasm32" AND DEFINED ENV{WASI_SYSROOT} AND NOT "$ENV{WASI_SYSROOT}" STREQUAL "")
    set(_ycxx_wasi_sysroot_default "$ENV{WASI_SYSROOT}")
  else()
    set(_ycxx_wasi_sysroot_default "")
  endif()
  set(YCXX_WASI_SYSROOT "${_ycxx_wasi_sysroot_default}" CACHE PATH
      "Path to the WASI sysroot directory (headers and libraries)")
endif()

if(NOT DEFINED YCXX_WASI_BUILTINS)
  if(DEFINED ENV{YCXX_WASI_BUILTINS} AND NOT "$ENV{YCXX_WASI_BUILTINS}" STREQUAL "")
    set(_ycxx_wasi_builtins_default "$ENV{YCXX_WASI_BUILTINS}")
  else()
    set(_ycxx_wasi_builtins_default "")
  endif()
  set(YCXX_WASI_BUILTINS "${_ycxx_wasi_builtins_default}" CACHE FILEPATH
      "Path to WebAssembly libclang_rt.builtins.a (optional)")
endif()

set(YCXX_LLVM_MAJOR "23" CACHE STRING "LLVM/Clang major version for WebAssembly cross-compilation")

list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES
     YCXX_WASM_TARGET YCXX_WASI_SYSROOT YCXX_WASI_BUILTINS YCXX_LLVM_MAJOR)

if(YCXX_WASM_TARGET MATCHES "^wasm64")
  set(CMAKE_SYSTEM_PROCESSOR wasm64)
elseif(YCXX_WASM_TARGET MATCHES "^wasm32")
  set(CMAKE_SYSTEM_PROCESSOR wasm32)
else()
  message(FATAL_ERROR
          "ycxx-wasm-toolchain: unsupported YCXX_WASM_TARGET '${YCXX_WASM_TARGET}' "
          "(expected wasm32-* or wasm64-*)")
endif()

if(YCXX_WASM_TARGET MATCHES "wasi")
  set(CMAKE_SYSTEM_NAME WASI)
else()
  set(CMAKE_SYSTEM_NAME Generic)
endif()

# Search target libraries/headers only inside root paths, packages in root and prefix paths,
# and host tools only on the host.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)

if(NOT "${YCXX_WASI_SYSROOT}" STREQUAL "")
  if(NOT IS_DIRECTORY "${YCXX_WASI_SYSROOT}")
    message(FATAL_ERROR "ycxx-wasm-toolchain: YCXX_WASI_SYSROOT '${YCXX_WASI_SYSROOT}' is not a directory")
  endif()
  set(CMAKE_SYSROOT "${YCXX_WASI_SYSROOT}")
  list(APPEND CMAKE_FIND_ROOT_PATH "${YCXX_WASI_SYSROOT}")
  list(REMOVE_DUPLICATES CMAKE_FIND_ROOT_PATH)
endif()

# Discover host Clang and LLVM binutils (always bypassing CMAKE_FIND_ROOT_PATH).
if(NOT CMAKE_C_COMPILER)
  if(DEFINED ENV{YCXX_CLANG} AND EXISTS "$ENV{YCXX_CLANG}")
    set(_ycxx_wasm_cc "$ENV{YCXX_CLANG}")
  else()
    find_program(_ycxx_wasm_cc NAMES clang-${YCXX_LLVM_MAJOR} clang NO_CMAKE_FIND_ROOT_PATH)
  endif()
  if(NOT _ycxx_wasm_cc)
    message(FATAL_ERROR
            "ycxx-wasm-toolchain: could not find clang-${YCXX_LLVM_MAJOR} or clang on PATH; "
            "pass -DCMAKE_C_COMPILER=... or set YCXX_LLVM_MAJOR")
  endif()
  set(CMAKE_C_COMPILER "${_ycxx_wasm_cc}" CACHE FILEPATH "C compiler for WebAssembly")
endif()

if(NOT CMAKE_CXX_COMPILER)
  if(DEFINED ENV{YCXX_CLANGXX} AND EXISTS "$ENV{YCXX_CLANGXX}")
    set(_ycxx_wasm_cxx "$ENV{YCXX_CLANGXX}")
  else()
    find_program(_ycxx_wasm_cxx NAMES clang++-${YCXX_LLVM_MAJOR} clang++ NO_CMAKE_FIND_ROOT_PATH)
  endif()
  if(NOT _ycxx_wasm_cxx)
    message(FATAL_ERROR
            "ycxx-wasm-toolchain: could not find clang++-${YCXX_LLVM_MAJOR} or clang++ on PATH; "
            "pass -DCMAKE_CXX_COMPILER=... or set YCXX_LLVM_MAJOR")
  endif()
  set(CMAKE_CXX_COMPILER "${_ycxx_wasm_cxx}" CACHE FILEPATH "C++ compiler for WebAssembly")
endif()

get_filename_component(_ycxx_wasm_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
get_filename_component(_ycxx_wasm_real "${CMAKE_CXX_COMPILER}" REALPATH)
get_filename_component(_ycxx_wasm_real_bin "${_ycxx_wasm_real}" DIRECTORY)
set(_ycxx_wasm_hints "${_ycxx_wasm_bin}" "${_ycxx_wasm_real_bin}")

if(NOT CMAKE_AR)
  find_program(_ycxx_wasm_ar NAMES llvm-ar-${YCXX_LLVM_MAJOR} llvm-ar
               HINTS ${_ycxx_wasm_hints} NO_CMAKE_FIND_ROOT_PATH)
  if(NOT _ycxx_wasm_ar)
    message(FATAL_ERROR "ycxx-wasm-toolchain: could not find llvm-ar-${YCXX_LLVM_MAJOR} or llvm-ar")
  endif()
  set(CMAKE_AR "${_ycxx_wasm_ar}" CACHE FILEPATH "Archiver for WebAssembly")
endif()

if(NOT CMAKE_NM)
  find_program(_ycxx_wasm_nm NAMES llvm-nm-${YCXX_LLVM_MAJOR} llvm-nm
               HINTS ${_ycxx_wasm_hints} NO_CMAKE_FIND_ROOT_PATH)
  if(NOT _ycxx_wasm_nm)
    message(FATAL_ERROR "ycxx-wasm-toolchain: could not find llvm-nm-${YCXX_LLVM_MAJOR} or llvm-nm")
  endif()
  set(CMAKE_NM "${_ycxx_wasm_nm}" CACHE FILEPATH "Symbol listing tool for WebAssembly")
endif()

if(NOT CMAKE_RANLIB)
  find_program(_ycxx_wasm_ranlib NAMES llvm-ranlib-${YCXX_LLVM_MAJOR} llvm-ranlib
               HINTS ${_ycxx_wasm_hints} NO_CMAKE_FIND_ROOT_PATH)
  if(_ycxx_wasm_ranlib)
    set(CMAKE_RANLIB "${_ycxx_wasm_ranlib}" CACHE FILEPATH "Archive index generator for WebAssembly")
  endif()
endif()

if(NOT CMAKE_LINKER)
  find_program(_ycxx_wasm_ld NAMES wasm-ld-${YCXX_LLVM_MAJOR} wasm-ld
               HINTS ${_ycxx_wasm_hints} NO_CMAKE_FIND_ROOT_PATH)
  if(_ycxx_wasm_ld)
    set(CMAKE_LINKER "${_ycxx_wasm_ld}" CACHE FILEPATH "Linker for WebAssembly")
  endif()
endif()

# Canonicalize deprecated -wasi target aliases (e.g. wasm32-wasi, wasm32-unknown-wasi) to -wasip1
# so Clang 23 does not emit -Wdeprecated (which fails -Werror builds and try_compile probes).
string(REGEX REPLACE "-wasi$" "-wasip1" _ycxx_wasm_compiler_target "${YCXX_WASM_TARGET}")
set(CMAKE_C_COMPILER_TARGET "${_ycxx_wasm_compiler_target}")
set(CMAKE_CXX_COMPILER_TARGET "${_ycxx_wasm_compiler_target}")

# Cross-compilation compiler/feature checks compile to static libraries so bare-metal targets
# and targets without linkable builtins can configure cleanly.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

if(CMAKE_SYSTEM_NAME STREQUAL "WASI" AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
  if(DEFINED ENV{YCXX_WASMTIME} AND NOT "$ENV{YCXX_WASMTIME}" STREQUAL "")
    set(_ycxx_wasm_emulator "$ENV{YCXX_WASMTIME}")
  else()
    find_program(_ycxx_wasm_emulator NAMES wasmtime NO_CMAKE_FIND_ROOT_PATH)
  endif()
  if(_ycxx_wasm_emulator)
    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "wasm64")
      set(CMAKE_CROSSCOMPILING_EMULATOR "${_ycxx_wasm_emulator};-W;memory64=y" CACHE STRING
          "Emulator for WebAssembly targets")
    else()
      set(CMAKE_CROSSCOMPILING_EMULATOR "${_ycxx_wasm_emulator}" CACHE STRING
          "Emulator for WebAssembly targets")
    endif()
  endif()
endif()

if(NOT "${YCXX_WASI_BUILTINS}" STREQUAL "")
  if(NOT EXISTS "${YCXX_WASI_BUILTINS}" OR IS_DIRECTORY "${YCXX_WASI_BUILTINS}")
    message(FATAL_ERROR "ycxx-wasm-toolchain: YCXX_WASI_BUILTINS '${YCXX_WASI_BUILTINS}' is not an existing file")
  endif()
  string(APPEND CMAKE_EXE_LINKER_FLAGS_INIT " -nodefaultlibs")
  if(CMAKE_SYSTEM_NAME STREQUAL "WASI" AND NOT "${YCXX_WASI_SYSROOT}" STREQUAL "")
    string(APPEND CMAKE_C_STANDARD_LIBRARIES_INIT " -lc \"${YCXX_WASI_BUILTINS}\"")
    string(APPEND CMAKE_CXX_STANDARD_LIBRARIES_INIT " -lc \"${YCXX_WASI_BUILTINS}\"")
  else()
    string(APPEND CMAKE_C_STANDARD_LIBRARIES_INIT " \"${YCXX_WASI_BUILTINS}\"")
    string(APPEND CMAKE_CXX_STANDARD_LIBRARIES_INIT " \"${YCXX_WASI_BUILTINS}\"")
  endif()
endif()
