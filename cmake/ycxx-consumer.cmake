# libycxx: the files that let a project that knows nothing about libycxx build against it
# (docs/BUILDING_PROJECTS.md), generated for the build tree and for the installation:
#
#   bin/ycxx-c++          the C++ compiler: the compiler libycxx was built with, its headers in
#                         place of the toolchain's (-nostdinc++, C++26: an older -std= is raised),
#                         its archives and runtime in place of libstdc++/libc++ (cmake/ycxx-c++.in)
#   bin/ycxx-cc           the matching C compiler (Clang on Linux: GCC 16's installation)
#   bin/ycxx-clang-scan-deps  Clang builds: the compiler's clang-scan-deps, where CMake looks for it
#   bin/ycxx-check-binary is a binary built against libycxx alone? (tools/ycxx-check-binary)
#   toolchain.cmake       a CMake toolchain file naming both compilers
#   libycxx.pc            pkg-config: the compile and link flags, for the plain compiler (the
#                         default kind's); libycxx-static.pc and libycxx-shared.pc for each kind
#                         built (DECISIONS §20.2)
#   meson-native.ini      a Meson native file naming both compilers; with both kinds built,
#                         meson-native-shared.ini, whose ycxx-c++ links the shared library
#
# ycxx-c++ links the default kind (static when the archives are built); $YCXX_LINKAGE=shared or
# static picks the other.
#
# Build tree: <build>/bin/ycxx-c++, <build>/bin/ycxx-cc, <build>/toolchain.cmake,
# <build>/pkgconfig/libycxx.pc, <build>/meson-native.ini (absolute paths).
# Installation: <prefix>/bin/{ycxx-c++,ycxx-cc,ycxx-check-binary},
# <prefix>/lib/cmake/libycxx/toolchain.cmake, <prefix>/lib/pkgconfig/libycxx.pc,
# <prefix>/share/libycxx/meson-native.ini (each finds the prefix relative to itself, so the
# installation can be moved; the compilers' own paths are absolute).
#
# The wrappers and pkg-config files are for YCXX_PAL=posix and YCXX_PAL=wasi:
# with YCXX_PAL=none the program's providers of the hosted layers are part of the link
# (ycxx_add_hosted_layer). The build's static module archive record is also used by tools/ycxx-cxx.

function(ycxx_consumer_files link_options)
  # Deferred source classification sets the private dependency. A standard module archive can
  # also be built for application imports, so its presence alone does not imply this edge.
  set(static_module_archive "")
  if(YCXX_STATIC)
    get_target_property(static_links ycxx LINK_LIBRARIES)
    if("ycxx_modules" IN_LIST static_links)
      set(static_module_archive libycxx-modules.a)
    endif()
  endif()
  file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/ycxx-static-module-archive"
       CONTENT "${static_module_archive}\n" @ONLY)
  if(NOT YCXX_PAL STREQUAL "posix" AND NOT YCXX_PAL STREQUAL "wasi")
    return()
  endif()

  set(stage ${CMAKE_CURRENT_BINARY_DIR}/consumer)
  file(MAKE_DIRECTORY ${stage} ${CMAKE_CURRENT_BINARY_DIR}/bin ${CMAKE_CURRENT_BINARY_DIR}/pkgconfig)
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(family gcc)
  else()
    set(family clang)
  endif()

  # What the compilers need besides libycxx's flags.
  set(gcc_install_dir "")
  set(libgcc "")
  set(cflags_extra "")
  set(libs_extra "")
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(family STREQUAL "clang" AND YCXX_GCC_INSTALL_DIR)
      set(gcc_install_dir "${YCXX_GCC_INSTALL_DIR}")
      set(cflags_extra " --gcc-install-dir=${gcc_install_dir}")
      set(libs_extra " --gcc-install-dir=${gcc_install_dir}")
    endif()
    # GCC 16's libgcc_s at run time (one unwinder per process), as tools/ycxx-cxx links it.
    set(probe "${CMAKE_CXX_COMPILER}")
    if(gcc_install_dir)
      list(APPEND probe "--gcc-install-dir=${gcc_install_dir}")
    endif()
    execute_process(COMMAND ${probe} -print-file-name=libgcc_s.so.1 OUTPUT_VARIABLE gcc_s
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    set(libgcc "-shared-libgcc")
    if(IS_ABSOLUTE "${gcc_s}")
      get_filename_component(gcc_s_dir "${gcc_s}" DIRECTORY)
      get_filename_component(gcc_s_dir "${gcc_s_dir}" REALPATH)
      string(APPEND libgcc " -Wl,-rpath,${gcc_s_dir}")
    endif()
  elseif(APPLE AND family STREQUAL "gcc")
    set(libgcc "-static-libgcc")
  endif()
  set(wasm_target "")
  if(CMAKE_CXX_COMPILER_TARGET)
    set(wasm_target "${CMAKE_CXX_COMPILER_TARGET}")
    string(APPEND cflags_extra " --target=${wasm_target}")
    string(APPEND libs_extra " --target=${wasm_target}")
  endif()
  set(wasm_sysroot "")
  if(CMAKE_SYSROOT)
    set(wasm_sysroot "${CMAKE_SYSROOT}")
    string(APPEND cflags_extra " --sysroot=${wasm_sysroot}")
    string(APPEND libs_extra " --sysroot=${wasm_sysroot}")
  endif()
  set(wasm_builtins "")
  if(DEFINED YCXX_WASI_BUILTINS AND NOT "${YCXX_WASI_BUILTINS}" STREQUAL "")
    set(wasm_builtins "${YCXX_WASI_BUILTINS}")
  endif()
  if(family STREQUAL "gcc")
    set(cflags_extra "${cflags_extra} -Wno-attributes")
  endif()
  if(NOT YCXX_EXCEPTIONS)
    set(cflags_extra "${cflags_extra} -fno-exceptions")
  endif()
  set(wasi_raw OFF)
  if(YCXX_PAL STREQUAL "wasi" AND NOT _ycxx_clib)
    set(wasi_raw ON)
    string(APPEND cflags_extra " -ffreestanding -nostdinc -isystem ${_ycxx_compiler_include}")
  endif()

  # The link options of ycxx::ycxx that are not archives: the allocation table's, and an
  # instrumented build's sanitizers.
  string(REPLACE "LINKER:" "-Wl," opts "${link_options}")
  list(JOIN opts " " opts)
  if(YCXX_SANITIZE)
    string(APPEND opts " -fsanitize=${YCXX_SANITIZE}")
    if(YCXX_SANITIZE MATCHES "undefined")
      string(APPEND opts " -fno-sanitize=vptr") # DECISIONS §6.8
    endif()
    if(YCXX_SANITIZE MATCHES "thread" AND family STREQUAL "clang")
      string(APPEND opts " -fno-sanitize-link-c++-runtime")
    endif()
  endif()

  # The wrapper's settings, in sh.
  set(YCXX_W_CXX "${CMAKE_CXX_COMPILER}")
  set(YCXX_W_FAMILY "${family}")
  set(YCXX_W_GCC_INSTALL_DIR "${gcc_install_dir}")
  set(YCXX_W_LIBGCC "${libgcc}")
  set(YCXX_W_LINK_OPTIONS "${opts}")
  set(YCXX_W_DEFAULT_LINKAGE ${YCXX_DEFAULT_LINKAGE})
  set(YCXX_W_STATIC_MODULE_ARCHIVE "${static_module_archive}")
  set(YCXX_W_WASM "")
  if(_ycxx_is_wasm)
    set(YCXX_W_WASM 1)
  endif()
  set(YCXX_W_TARGET "${wasm_target}")
  set(YCXX_W_SYSROOT "${wasm_sysroot}")
  set(YCXX_W_BUILTINS "${wasm_builtins}")
  set(YCXX_W_FREESTANDING "")
  set(YCXX_W_COMPILER_INCLUDE "")
  set(YCXX_W_WASI_CRT "")
  if(wasi_raw)
    set(YCXX_W_FREESTANDING 1)
    set(YCXX_W_COMPILER_INCLUDE "${_ycxx_compiler_include}")
    if(YCXX_STATIC)
      set(YCXX_W_WASI_CRT "libycxx-wasi-crt.a")
    endif()
  endif()
  set(YCXX_W_LIBM "")
  if(_ycxx_clib)
    set(YCXX_W_LIBM "-lm")
    if(_ycxx_wasi_printscan_ld)
      string(APPEND YCXX_W_LIBM " -lc-printscan-long-double")
    endif()
  endif()
  set(YCXX_W_STATIC "")
  set(YCXX_W_SHARED "")
  set(YCXX_W_EXCEPTIONS_FLAG "")
  if(NOT YCXX_EXCEPTIONS)
    set(YCXX_W_EXCEPTIONS_FLAG " -fno-exceptions")
  endif()
  if(YCXX_STATIC)
    set(YCXX_W_STATIC 1)
  endif()
  set(soname "")
  if(YCXX_SHARED)
    set(YCXX_W_SHARED 1)
    # The shared library by the name its consumers record (a symbolic link in both trees).
    if(APPLE)
      set(soname "libycxx.${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.dylib")
    else()
      set(soname "libycxx.so.${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
    endif()
  endif()
  set(YCXX_W_SONAME "${soname}")
  set(c_extra "")
  if(wasm_target)
    string(APPEND c_extra " '--target=${wasm_target}'")
  endif()
  if(wasm_sysroot)
    string(APPEND c_extra " '--sysroot=${wasm_sysroot}'")
  endif()
  if(gcc_install_dir)
    string(APPEND c_extra " '--gcc-install-dir=${gcc_install_dir}'")
  endif()
  if(wasi_raw)
    set(c_wrapper [=[#!/bin/sh
# ycxx-cc: the C compiler that goes with ycxx-c++ (generated by cmake/ycxx-consumer.cmake):
# freestanding raw-WASI C without a C sysroot, linking libycxx-wasi-crt.a.
# $YCXX_CC: run this compiler instead.
here=$(cd "$(dirname "$0")" && pwd)
@YCXX_W_LOCATE@
query=1
for a in "$@"; do
  case $a in
    -v|--help|--version|-dumpversion|-dumpfullversion|-dumpmachine|-print-*|--print-*) ;;
    *) query=0; break ;;
  esac
done
[ $query = 1 ] && exec ${YCXX_CC:-'@CMAKE_C_COMPILER@'}@c_extra@ "$@"
link=1
for a in "$@"; do case $a in -c|-S|-E|-fsyntax-only|-M|-MM|--precompile) link=0 ;; esac; done
if [ $link = 1 ]; then
  has_entry=0
  exec_model=command
  next_xlinker=0
  for a in "$@"; do
    if [ $next_xlinker = 1 ]; then
      next_xlinker=0
      case $a in
        --no-entry|--entry=*|--entry|-e=*|-e) has_entry=1 ;;
      esac
      continue
    fi
    case $a in
      -Xlinker) next_xlinker=1 ;;
      -nostartfiles|-e|-e=*) has_entry=1 ;;
      -mexec-model=reactor) exec_model=reactor ;;
      -mexec-model=command) exec_model=command ;;
      -Wl,*)
        wl=${a#-Wl,}
        case ",$wl," in
          *,--no-entry,*|*,--entry=*,*|*,--entry,*|*,-e=*,*|*,-e,*) has_entry=1 ;;
        esac ;;
    esac
  done
  if [ $has_entry = 1 ]; then
    entry_flag=
  elif [ $exec_model = reactor ]; then
    entry_flag=-Wl,--entry=_initialize
  else
    entry_flag=-Wl,--entry=_start
  fi
  exec ${YCXX_CC:-'@CMAKE_C_COMPILER@'}@c_extra@ -ffreestanding -nostdinc -isystem '@_ycxx_c_compiler_include@' "$@" -nostdlib $entry_flag "$libdir/libycxx-wasi-crt.a"
fi
exec ${YCXX_CC:-'@CMAKE_C_COMPILER@'}@c_extra@ -ffreestanding -nostdinc -isystem '@_ycxx_c_compiler_include@' "$@"
]=])
  elseif(wasm_builtins)
    set(c_libc "")
    if(_ycxx_clib)
      set(c_libc " -lc")
    endif()
    set(c_wrapper [=[#!/bin/sh
# ycxx-cc: the C compiler that goes with ycxx-c++ (generated by cmake/ycxx-consumer.cmake): C needs
# nothing of libycxx; pass external WebAssembly compiler-rt builtins at link time.
# $YCXX_CC: run this compiler instead.
query=1
for a in "$@"; do
  case $a in
    -v|--help|--version|-dumpversion|-dumpfullversion|-dumpmachine|-print-*|--print-*) ;;
    *) query=0; break ;;
  esac
done
[ $query = 1 ] && exec ${YCXX_CC:-'@CMAKE_C_COMPILER@'}@c_extra@ "$@"
link=1
for a in "$@"; do case $a in -c|-S|-E|-fsyntax-only|-M|-MM|--precompile) link=0 ;; esac; done
if [ $link = 1 ]; then
  exec ${YCXX_CC:-'@CMAKE_C_COMPILER@'}@c_extra@ "$@" -nodefaultlibs@c_libc@ '@wasm_builtins@'
fi
exec ${YCXX_CC:-'@CMAKE_C_COMPILER@'}@c_extra@ "$@"
]=])
  else()
    set(c_wrapper [=[#!/bin/sh
# ycxx-cc: the C compiler that goes with ycxx-c++ (generated by cmake/ycxx-consumer.cmake): C needs
# nothing of libycxx; on Linux, Clang uses GCC 16's installation for its startup files and libgcc.
# $YCXX_CC: run this compiler instead.
exec ${YCXX_CC:-'@CMAKE_C_COMPILER@'}@c_extra@ "$@"
]=])
  endif()

  # Build tree: absolute paths.
  set(YCXX_W_LOCATE "include='${YCXX_INCLUDE}' generated='${YCXX_GENERATED_INCLUDE}' libdir='${CMAKE_CURRENT_BINARY_DIR}'")
  set(YCXX_W_INCLUDES [=[-isystem "$include" -isystem "$generated"]=])
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ycxx-c++.in ${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-c++ @ONLY
                 FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
  file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-cc CONTENT "${c_wrapper}" @ONLY)
  file(CHMOD ${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-cc
       PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)

  # Installation: paths relative to the file's own directory.
  file(RELATIVE_PATH bin_to_prefix "/p/${CMAKE_INSTALL_BINDIR}" "/p")
  file(RELATIVE_PATH cmake_to_prefix "/p/${CMAKE_INSTALL_LIBDIR}/cmake/libycxx" "/p")
  file(RELATIVE_PATH pc_to_prefix "/p/${CMAKE_INSTALL_LIBDIR}/pkgconfig" "/p")
  file(RELATIVE_PATH share_to_prefix "/p/${CMAKE_INSTALL_DATADIR}/libycxx" "/p")
  foreach(v bin_to_prefix cmake_to_prefix pc_to_prefix share_to_prefix)
    string(REGEX REPLACE "/$" "" ${v} "${${v}}")
  endforeach()
  set(YCXX_W_LOCATE "prefix=$(cd \"$here/${bin_to_prefix}\" && pwd)
include=$prefix/${YCXX_INSTALL_INCLUDEDIR} libdir=$prefix/${CMAKE_INSTALL_LIBDIR}")
  set(YCXX_W_INCLUDES [=[-isystem "$include"]=])
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/ycxx-c++.in ${stage}/ycxx-c++ @ONLY)
  file(CONFIGURE OUTPUT ${stage}/ycxx-cc CONTENT "${c_wrapper}" @ONLY)

  # The toolchain files.
  set(toolchain_head [=[# libycxx's CMake toolchain file for projects that know nothing about libycxx
# (docs/BUILDING_PROJECTS.md; generated by cmake/ycxx-consumer.cmake):
#   cmake -S <project> -B <build> -DCMAKE_TOOLCHAIN_FILE=<this file>
# The C++ compiler is libycxx's ycxx-c++, which adds libycxx's headers, C++26 (raising an older
# -std=), archives and runtime to every compilation and link of the project: its targets, its
# try_compile checks and the FetchContent projects it builds. ExternalProject builds need it passed
# on (-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}).
]=])
  # Clang: CMake scans C++20 sources for module dependencies with clang-scan-deps, which it looks
  # for next to the compiler; ycxx-c++ has none next to it, so name the compiler's own. (It sees
  # the command line as written, without the wrapper's flags: enough to find module imports.)
  set(scan "")
  if(family STREQUAL "clang")
    get_filename_component(cxx_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    get_filename_component(cxx_real "${CMAKE_CXX_COMPILER}" REALPATH)
    get_filename_component(cxx_real_dir "${cxx_real}" DIRECTORY)
    string(REGEX MATCH "^[0-9]+" clang_major "${CMAKE_CXX_COMPILER_VERSION}")
    find_program(scan_deps NAMES clang-scan-deps-${clang_major} clang-scan-deps
                 HINTS "${cxx_dir}" "${cxx_real_dir}" NO_CACHE)
    if(scan_deps)
      # bin/ycxx-clang-scan-deps too: CMake looks for <prefix>clang-scan-deps next to the compiler,
      # the prefix taken from its name (ycxx-), when no toolchain file names it (CC/CXX).
      set(scan_wrapper "#!/bin/sh\n# ycxx-clang-scan-deps: the clang-scan-deps of libycxx's Clang, next to ycxx-c++ for CMake's\n# module scanning (generated by cmake/ycxx-consumer.cmake).\nexec '${scan_deps}' \"$@\"\n")
      foreach(out ${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-clang-scan-deps ${stage}/ycxx-clang-scan-deps)
        file(WRITE ${out} "${scan_wrapper}")
        file(CHMOD ${out} PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
      endforeach()
      if(YCXX_INSTALL)
        install(PROGRAMS ${stage}/ycxx-clang-scan-deps DESTINATION ${CMAKE_INSTALL_BINDIR})
      endif()
      set(scan "set(CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS \"${scan_deps}\" CACHE FILEPATH \"clang-scan-deps of libycxx's Clang\")\n")
    endif()
  endif()
  set(osx "")
  if(APPLE AND CMAKE_OSX_SYSROOT)
    set(osx "if(NOT CMAKE_OSX_SYSROOT)\n  set(CMAKE_OSX_SYSROOT \"${CMAKE_OSX_SYSROOT}\")\nendif()\n")
  endif()
  set(wasm_tc "")
  if(_ycxx_is_wasm)
    string(APPEND wasm_tc "set(CMAKE_SYSTEM_NAME \"${CMAKE_SYSTEM_NAME}\")\n")
    string(APPEND wasm_tc "set(CMAKE_SYSTEM_PROCESSOR \"${CMAKE_SYSTEM_PROCESSOR}\")\n")
    if(CMAKE_AR)
      string(APPEND wasm_tc "set(CMAKE_AR \"${CMAKE_AR}\" CACHE FILEPATH \"Archiver for WebAssembly\")\n")
    endif()
    if(CMAKE_NM)
      string(APPEND wasm_tc "set(CMAKE_NM \"${CMAKE_NM}\" CACHE FILEPATH \"Symbol listing tool for WebAssembly\")\n")
    endif()
    if(CMAKE_RANLIB)
      string(APPEND wasm_tc "set(CMAKE_RANLIB \"${CMAKE_RANLIB}\" CACHE FILEPATH \"Archive index generator for WebAssembly\")\n")
    endif()
  endif()
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/toolchain.cmake "${toolchain_head}
set(CMAKE_CXX_COMPILER \"${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-c++\")
set(CMAKE_C_COMPILER \"${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-cc\")
${scan}${osx}${wasm_tc}")
  file(WRITE ${stage}/toolchain.cmake "${toolchain_head}
get_filename_component(_ycxx_prefix \"\${CMAKE_CURRENT_LIST_DIR}/${cmake_to_prefix}\" ABSOLUTE)
set(CMAKE_CXX_COMPILER \"\${_ycxx_prefix}/${CMAKE_INSTALL_BINDIR}/ycxx-c++\")
set(CMAKE_C_COMPILER \"\${_ycxx_prefix}/${CMAKE_INSTALL_BINDIR}/ycxx-cc\")
unset(_ycxx_prefix)
${scan}${osx}${wasm_tc}")

  # pkg-config, for the plain compiler (CXX=${CMAKE_CXX_COMPILER}).
  if(APPLE OR _ycxx_is_wasm)
    set(group_begin "")
    set(group_end "")
  else()
    set(group_begin "-Wl,--start-group ")
    set(group_end " -Wl,--end-group")
  endif()
  set(pc_nodefaultlibs "")
  set(pc_builtins "")
  if(wasm_builtins)
    set(pc_nodefaultlibs " -nodefaultlibs")
    if(_ycxx_clib)
      set(pc_builtins " -lc ${wasm_builtins}")
    else()
      set(pc_builtins " ${wasm_builtins}")
    endif()
  endif()
  set(pc_libm "")
  if(_ycxx_clib)
    set(pc_libm " -lm")
    if(_ycxx_wasi_printscan_ld)
      string(APPEND pc_libm " -lc-printscan-long-double")
    endif()
  endif()
  set(pc_stdlib "-nostdlib++")
  set(pc_wasi_crt "")
  if(wasi_raw)
    set(pc_stdlib "-nostdlib")
    if(YCXX_STATIC)
      set(pc_wasi_crt " \${libdir}/libycxx-wasi-crt.a")
    endif()
  endif()
  set(pc_common "Description: An independent C++26 standard library, implemented from the working draft (for ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}: ${CMAKE_CXX_COMPILER})
Version: ${PROJECT_VERSION}
")
  set(pc_kinds "")
  if(YCXX_STATIC)
    list(APPEND pc_kinds static)
    set(pc_static_modules "")
    if(static_module_archive)
      set(pc_static_modules " \${libdir}/${static_module_archive}")
    endif()
    set(pc_static "Name: libycxx
${pc_common}Cflags: -std=c++26 -nostdinc++ @PC_INCLUDES@${cflags_extra}
Libs: ${pc_stdlib}${pc_nodefaultlibs} ${opts} ${group_begin}\${libdir}/libycxx.a \${libdir}/libycxx-abi.a${pc_static_modules}${pc_wasi_crt}${group_end}${pc_libm} ${libgcc}${pc_builtins}${libs_extra}
")
  endif()
  if(YCXX_SHARED)
    list(APPEND pc_kinds shared)
    # Shared mode (DECISIONS §20.2): compiled with YCXX_SHARED; the shared library and each image's
    # part of it, with a run path. An installation on ELF has the linker script libycxx.so, so
    # -lycxx links both; the build tree and Mach-O name the pair.
    set(pc_shared_libs "\${libdir}/${soname} \${libdir}/libycxx_nonshared.a")
    set(pc_shared "Name: libycxx
${pc_common}Cflags: -std=c++26 -nostdinc++ -DYCXX_SHARED @PC_INCLUDES@${cflags_extra}
Libs: -nostdlib++ ${opts} @PC_SHARED_LIBS@ -Wl,-rpath,\${libdir}${pc_libm} ${libgcc}${libs_extra}
")
  endif()
  foreach(kind IN LISTS pc_kinds)
    set(pc_body "${pc_${kind}}")
    string(REPLACE "  " " " pc_body "${pc_body}")
    # Build tree: the sources' headers, then the generated ones.
    string(REPLACE "@PC_INCLUDES@" "-isystem \${includedir} -isystem ${YCXX_GENERATED_INCLUDE}" pc "${pc_body}")
    string(REPLACE "@PC_SHARED_LIBS@" "${pc_shared_libs}" pc "${pc}")
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/pkgconfig/libycxx-${kind}.pc
         "includedir=${YCXX_INCLUDE}\nlibdir=${CMAKE_CURRENT_BINARY_DIR}\n\n${pc}")
    string(REPLACE "@PC_INCLUDES@" "-isystem \${includedir}" pc "${pc_body}")
    if(APPLE)
      string(REPLACE "@PC_SHARED_LIBS@" "${pc_shared_libs}" pc "${pc}")
    else()
      string(REPLACE "@PC_SHARED_LIBS@" "-L\${libdir} -lycxx" pc "${pc}")
    endif()
    file(WRITE ${stage}/libycxx-${kind}.pc "prefix=\${pcfiledir}/${pc_to_prefix}
includedir=\${prefix}/${YCXX_INSTALL_INCLUDEDIR}
libdir=\${prefix}/${CMAKE_INSTALL_LIBDIR}

${pc}")
  endforeach()
  # libycxx.pc: the default kind's.
  file(COPY_FILE ${CMAKE_CURRENT_BINARY_DIR}/pkgconfig/libycxx-${YCXX_DEFAULT_LINKAGE}.pc
       ${CMAKE_CURRENT_BINARY_DIR}/pkgconfig/libycxx.pc)
  file(COPY_FILE ${stage}/libycxx-${YCXX_DEFAULT_LINKAGE}.pc ${stage}/libycxx.pc)

  # Meson native files.
  set(meson_head "# libycxx's Meson native file (docs/BUILDING_PROJECTS.md; generated by cmake/ycxx-consumer.cmake):
#   meson setup <build> --native-file <this file>
")
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/meson-native.ini "${meson_head}
[binaries]
c = '${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-cc'
cpp = '${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-c++'
")
  file(WRITE ${stage}/meson-native.ini "${meson_head}
[binaries]
c = '@DIRNAME@' / '${share_to_prefix}/${CMAKE_INSTALL_BINDIR}/ycxx-cc'
cpp = '@DIRNAME@' / '${share_to_prefix}/${CMAKE_INSTALL_BINDIR}/ycxx-c++'
")
  # With both kinds: the shared library's (ycxx-c++ with YCXX_LINKAGE=shared).
  if(YCXX_STATIC AND YCXX_SHARED)
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/meson-native-shared.ini "${meson_head}
[binaries]
c = '${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-cc'
cpp = ['env', 'YCXX_LINKAGE=shared', '${CMAKE_CURRENT_BINARY_DIR}/bin/ycxx-c++']
")
    file(WRITE ${stage}/meson-native-shared.ini "${meson_head}
[binaries]
c = '@DIRNAME@' / '${share_to_prefix}/${CMAKE_INSTALL_BINDIR}/ycxx-cc'
cpp = ['env', 'YCXX_LINKAGE=shared', '@DIRNAME@' / '${share_to_prefix}/${CMAKE_INSTALL_BINDIR}/ycxx-c++']
")
  endif()

  if(YCXX_INSTALL)
    install(PROGRAMS ${stage}/ycxx-c++ ${stage}/ycxx-cc ${CMAKE_CURRENT_SOURCE_DIR}/tools/ycxx-check-binary
            DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/tools/lib/ycxx_linkage.py
            DESTINATION ${CMAKE_INSTALL_DATADIR}/libycxx/python)
    install(FILES ${stage}/toolchain.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/libycxx)
    foreach(kind IN LISTS pc_kinds)
      install(FILES ${stage}/libycxx-${kind}.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
    endforeach()
    install(FILES ${stage}/libycxx.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
    install(FILES ${stage}/meson-native.ini DESTINATION ${CMAKE_INSTALL_DATADIR}/libycxx)
    if(YCXX_STATIC AND YCXX_SHARED)
      install(FILES ${stage}/meson-native-shared.ini DESTINATION ${CMAKE_INSTALL_DATADIR}/libycxx)
    endif()
  endif()
endfunction()
