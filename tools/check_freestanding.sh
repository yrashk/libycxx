#!/bin/sh
# Freestanding check: every core header (and every header [compliance] requires) must compile in a TU built with
#   -ffreestanding -nostdlib -nostdinc -fno-exceptions -fno-rtti
# plus the compiler's own header directory (core uses its <stddef.h>, DECISIONS §3; no C library)
# and the smoke test must link with no C library for bare-metal targets.
set -e
repo=$(cd "$(dirname "$0")/.." && pwd)
. "$repo/tools/lib/ui.sh"
. "$repo/tools/lib/env.sh"
ycxx_env_load
# Compilers: the YCXX_* variables of tools/toolchain/activate.*, else the -16/-23 names.
gcc=${YCXX_GCC:-gcc-16} gxx=${YCXX_GXX:-g++-16}
clang=${YCXX_CLANG:-clang-23} clangxx=${YCXX_CLANGXX:-clang++-23}
lld=${YCXX_LLD:-ld.lld-23} llvm_ar=${YCXX_LLVM_AR:-llvm-ar-23}
out=$repo/build/freestanding
mkdir -p "$out"
# Every core header, every header with a freestanding subset, and every header of [compliance]'s
# Table 27 (some of which, such as <exception> and <typeinfo>, need the ABI runtime only when used
# with exceptions or RTTI).
cores=$(python3 -c "import sys; sys.path.insert(0,'$repo/tools')
from headers import CORE, CORE_EXTENSIONS, FREESTANDING_SUBSET, FREESTANDING_REQUIRED
print(' '.join(dict.fromkeys(CORE + CORE_EXTENSIONS + FREESTANDING_SUBSET + FREESTANDING_REQUIRED)))")
base_flags="-std=c++26 -ffreestanding -nostdinc -nostdinc++ -isystem $repo/include -fno-exceptions -fno-rtti -O2 -Wall -Wextra -Werror"
fail=0
run() { # compiler-command target-label C-compiler linker [skip-link-reason]
  cc=$1; label=$2   # $3: C compiler for rt.c, $4: linker; $5: when set, no smoke link (why)
  # -nostdinc drops the compiler's own headers too; core needs its <stddef.h> (::max_align_t).
  flags="$base_flags -isystem $($cc -print-file-name=include)"
  ui_section "Freestanding: ${label}"
  ui_cmd $cc $flags -c "<each header>"
  nbad=0
  for h in $cores; do
    stem=$(echo "$h" | tr -c 'a-z0-9\n' '_')
    printf '#include <%s>\nint ycxx_header_check_%s;\n' "$h" "$stem" > "$out/h_$stem.cpp"
    if ! $cc $flags -c "$out/h_$stem.cpp" -o "$out/h_$stem.$label.o" 2> "$out/h_$stem.$label.log"; then
      ui_fail "[${label}] <$h>"; sed 's/^/    /' "$out/h_$stem.$label.log" | head -10; fail=1; nbad=$((nbad + 1))
    fi
  done
  [ $nbad = 0 ] && ui_ok "[${label}] all $(echo $cores | wc -w | tr -d ' ') core and freestanding headers compile"
  if [ -n "${5:-}" ]; then
    ui_skip "[${label}] smoke link" "($5)"
    return
  fi
  rm -f "$out/smoke.$label.elf"
  ui_cmd $4 smoke.o smoke_o0.o rt.o fsrt.a -o "$out/smoke.$label.elf"
  if $cc $flags -c "$repo/tests/freestanding/smoke.cpp" -o "$out/smoke.$label.o" 2> "$out/smoke.$label.log" &&
     $cc $flags -O0 -c "$repo/tests/freestanding/smoke_o0.cpp" -o "$out/smoke_o0.$label.o" 2>> "$out/smoke.$label.log" &&
     $3 -ffreestanding -nostdlib -O2 -c "$repo/tests/freestanding/rt.c" -o "$out/rt.$label.o" 2>> "$out/smoke.$label.log" &&
     build_fsrt "$cc" "$label" 2>> "$out/smoke.$label.log" &&
     $4 "$out/smoke.$label.o" "$out/smoke_o0.$label.o" "$out/rt.$label.o" "$out/fsrt.$label.a" \
        -o "$out/smoke.$label.elf" 2>> "$out/smoke.$label.log"; then
    ui_ok "[${label}] smoke program and freestanding runtime link with no C library"
  else
    ui_fail "[${label}] smoke"; sed 's/^/    /' "$out/smoke.$label.log" | head -20; fail=1
  fi
}
# One source of libycxx-freestanding.a, for one target.
compile_fsrt() {
  # One function per file; GCC: no zero fill of the charconv work buffers (CMakeLists.txt).
  case "$2" in gcc*) nw="-Wno-sized-deallocation -ftrivial-auto-var-init=uninitialized" ;; *) nw= ;; esac
  $1 $flags $nw -c "$3" -o "$out/fsrt.$2/$(basename "$3" .cpp).o"
}
# libycxx-freestanding.a for one target: the allocation-function defaults, std::nothrow and
# floating-point <charconv>, the <atomic> lock and wait tables, <debugging> and the default PAL
# wait and debugger hooks, and the static mode's link-time marker (DECISIONS §20.2). Hidden
# visibility, as the hosted archives (DECISIONS §2). A module unit (*.cppm, DECISIONS §21) is lowered
# to a plain translation unit first, as CMake does with YCXX_SOURCE_MODULES=OFF.
build_fsrt() {
  rm -rf "$out/fsrt.$2" && mkdir -p "$out/fsrt.$2"
  for d in runtime/new freestanding/new runtime/charconv runtime/atomic runtime/debugging \
           runtime/contracts freestanding/contracts freestanding/pal; do
    for f in "$repo/src/$d"/*.cpp "$repo/src/$d"/*.cppm; do
      [ -e "$f" ] || continue
      case $f in
        *.cppm)
          n=$(basename "$f" .cppm)
          cmake -DINPUT="$f" -DOUTPUT="$out/fsrt.$2/$n.cpp" -DMODE=plain \
                -DSTD_MODULE="$repo/modules/std.cppm" -DSTD_COMPAT_MODULE="$repo/modules/std.compat.cppm" \
                -P "$repo/cmake/ycxx-lower-module-unit.cmake" || return 1
          f=$out/fsrt.$2/$n.cpp ;;
      esac
      compile_fsrt "$1" "$2" "$f" || return 1
    done
  done
  compile_fsrt "$1" "$2" "$repo/src/runtime/linkage/static.cpp" || return 1
  rm -f "$out/fsrt.$2.a" && $llvm_ar rcs "$out/fsrt.$2.a" "$out/fsrt.$2"/*.o
}
run "$clangxx --target=x86_64-unknown-none-elf" clang-x86_64 "$clang --target=x86_64-unknown-none-elf" "$lld -e _start"
run "$clangxx --target=riscv64-unknown-elf -march=rv64gc -mabi=lp64d" clang-riscv64 "$clang --target=riscv64-unknown-elf -march=rv64gc -mabi=lp64d" "$lld -e _start"
find_wasm_ld() {
  if [ -n "${YCXX_WASM_LD:-}" ]; then printf '%s' "$YCXX_WASM_LD"; return 0; fi
  lld_dir=
  case $lld in
    */*) lld_dir=${lld%/*}; [ -n "$lld_dir" ] || lld_dir=/ ;;
  esac
  for d in "${YCXX_CLANG_BIN:-}" "$lld_dir"; do
    [ -n "$d" ] && [ "$d" != "." ] || continue
    for n in wasm-ld-23 wasm-ld; do
      if [ -f "$d/$n" ] && [ -x "$d/$n" ]; then printf '%s' "$d/$n"; return 0; fi
    done
  done
  command -v wasm-ld-23 2>/dev/null || command -v wasm-ld 2>/dev/null || true
}
# Run a linked freestanding Wasm smoke binary in wasmtime when available.
# Usage: run_wasm_smoke <label> <bin> [wasmtime-flags...]
run_wasm_smoke() {
  wlabel=$1; wbin=$2; shift 2
  if [ -z "$wasmtime" ]; then
    ui_skip "[${wlabel}] smoke run" "(wasmtime not found)"
    return 0
  fi
  [ -f "$wbin" ] || return 0
  wlog="$out/smoke.${wlabel}.run.log"
  ui_cmd "$wasmtime" "$@" "$wbin"
  if ! "$wasmtime" "$@" "$wbin" >/dev/null 2>"$wlog"; then
    ui_fail "[${wlabel}] smoke run (_start)"
    sed 's/^/    /' "$wlog" | head -20
    fail=1
    return 0
  fi
  ui_cmd "$wasmtime" "$@" --invoke ycxx_freestanding_main "$wbin"
  if got=$("$wasmtime" "$@" --invoke ycxx_freestanding_main "$wbin" 2>"$wlog"); then
    :
  else
    ui_fail "[${wlabel}] smoke run (ycxx_freestanding_main)"
    sed 's/^/    /' "$wlog" | head -20
    fail=1
    return 0
  fi
  case $got in
    ''|0?*|*[!0-9]*|???????????*)
      ui_fail "[${wlabel}] smoke run (ycxx_freestanding_main)" "(non-integer return: '${got}')"
      fail=1
      return 0 ;;
  esac
  # tests/freestanding/smoke.cpp: ycxx_freestanding_main returns 72 + std::memalignment(v)
  # for stack int v[3], so (got - 72) must be a power of two >= alignof(int) (4).
  ma=$((got - 72))
  if [ "$ma" -lt 4 ] || [ $((ma & (ma - 1))) -ne 0 ]; then
    ui_fail "[${wlabel}] smoke run (ycxx_freestanding_main)" "(unexpected return ${got}; expected 72 + power-of-two >= 4)"
    fail=1
    return 0
  fi
  ui_cmd "$wasmtime" "$@" --invoke ycxx_freestanding_o0 "$wbin"
  if got_o0=$("$wasmtime" "$@" --invoke ycxx_freestanding_o0 "$wbin" 2>"$wlog"); then
    :
  else
    ui_fail "[${wlabel}] smoke run (ycxx_freestanding_o0)"
    sed 's/^/    /' "$wlog" | head -20
    fail=1
    return 0
  fi
  if [ "$got_o0" != "4" ]; then
    ui_fail "[${wlabel}] smoke run (ycxx_freestanding_o0)" "(unexpected return '${got_o0}'; expected 4)"
    fail=1
    return 0
  fi
  ui_ok "[${wlabel}] smoke runs in wasmtime (main -> ${got}, o0 -> ${got_o0})"
}
wasm_ld=$(find_wasm_ld)
wasmtime=${YCXX_WASMTIME:-$(command -v wasmtime 2>/dev/null || true)}
if [ -n "$wasm_ld" ]; then
  run "$clangxx --target=wasm32-unknown-unknown" clang-wasm32 "$clang --target=wasm32-unknown-unknown" "$wasm_ld --entry=_start --export=_start --export=ycxx_freestanding_main --export=ycxx_freestanding_o0"
  run_wasm_smoke clang-wasm32 "$out/smoke.clang-wasm32.elf"
  run "$clangxx --target=wasm64-unknown-unknown" clang-wasm64 "$clang --target=wasm64-unknown-unknown" "$wasm_ld -mwasm64 --entry=_start --export=_start --export=ycxx_freestanding_main --export=ycxx_freestanding_o0"
  run_wasm_smoke clang-wasm64 "$out/smoke.clang-wasm64.elf" -W memory64=y
else
  run "$clangxx --target=wasm32-unknown-unknown" clang-wasm32 "$clang --target=wasm32-unknown-unknown" "" "wasm-ld not found"
  run "$clangxx --target=wasm64-unknown-unknown" clang-wasm64 "$clang --target=wasm64-unknown-unknown" "" "wasm-ld not found"
fi
# GCC lowers some builtins (e.g. __builtin_popcountll without -mpopcnt) to libgcc helpers, so
# freestanding programs built with GCC link libgcc, as GCC itself requires.
# The host GCC's own target: the bare-metal link needs ELF objects, so a GCC producing Mach-O or
# PE (Homebrew's on macOS) checks the headers only; an ELF cross GCC can be named by YCXX_GXX.
gcc_target=$($gxx -dumpmachine)
gcc_bare_flags=
case $gcc_target in
  aarch64*)
    # Linux GCC defaults to helpers that probe libc's auxiliary vector for LSE support.
    # A bare-metal program uses the base ISA's inline atomics and has no libc to query.
    gcc_bare_flags=-mno-outline-atomics ;;
esac
case $gcc_target in
  *darwin*|*mingw*|*cygwin*|*windows*) gcc_nolink="GCC targets $gcc_target, not ELF: a bare-metal link needs an ELF cross GCC" ;;
  *) gcc_nolink= ;;
esac
run "$gxx $gcc_bare_flags" "gcc-${gcc_target%%-*}" "$gcc $gcc_bare_flags" "$lld -e _start $($gcc -print-libgcc-file-name)" "$gcc_nolink"
exit $fail
