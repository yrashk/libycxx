#!/bin/sh
# End-to-end verification of the hosted wasm64-wasip1 runtime (raw wasi_snapshot_preview1 PAL
# layers without an external C sysroot). Builds and validates every binary with
# wasm-validate --enable-memory64 and executes it under both `wasmtime -W memory64=y` and
# default `wasmtime`.
set -eu
repo=$(cd "$(dirname "$0")/.." && pwd)
cd "$repo"
. "$repo/tools/lib/env.sh"

build_dir=${YCXX_WASM64_BUILD:-$repo/build/wasm64-wasip1}
cxx=$build_dir/bin/ycxx-c++
cc=$build_dir/bin/ycxx-cc
out=$build_dir/wasm64-tests

if [ ! -x "$cxx" ] || [ ! -x "$cc" ]; then
  echo "error: $cxx or $cc missing; configure and build build/wasm64-wasip1 first" >&2
  exit 1
fi

ycxx_wasmtime_cmd
wt=$ycxx_wasmtime

validate=
if command -v wasm-validate >/dev/null 2>&1; then
  validate=wasm-validate
else
  echo "error: wasm-validate not found on PATH" >&2
  exit 1
fi

rm -rf "$out"
mkdir -p "$out"

pass=0

fail() {
  echo "FAIL: $*" >&2
  exit 1
}

run_both_wasmtime() {
  label=$1
  wasm=$2
  shift 2
  "$validate" --enable-memory64 "$wasm" || fail "$label: wasm-validate --enable-memory64 failed"
  "$wt" -W memory64=y "$@" "$wasm" >"$out/$label.m64.out" 2>"$out/$label.m64.err" ||
    fail "$label: wasmtime -W memory64=y exited non-zero"
  "$wt" "$@" "$wasm" >"$out/$label.def.out" 2>"$out/$label.def.err" ||
    fail "$label: default wasmtime exited non-zero"
  cmp -s "$out/$label.m64.out" "$out/$label.def.out" ||
    fail "$label: stdout differed between -W memory64=y and default wasmtime"
  cmp -s "$out/$label.m64.err" "$out/$label.def.err" ||
    fail "$label: stderr differed between -W memory64=y and default wasmtime"
}

echo "==> Wrapper queries (ycxx-c++ / ycxx-cc)"
for tool in "$cxx" "$cc"; do
  mach=$("$tool" -dumpmachine)
  case $mach in
    wasm64-*) ;;
    *) fail "$tool -dumpmachine returned unexpected '$mach'" ;;
  esac
  "$tool" --version >/dev/null || fail "$tool --version failed"
  "$tool" --help >/dev/null || fail "$tool --help failed"
  if "$tool" >/dev/null 2>&1; then
    fail "$tool with 0 args unexpectedly succeeded"
  fi
done
pass=$((pass + 1))

echo "==> C smoke (2-arg main and 0-arg main(void) with -Wl,--fatal-warnings)"
"$cc" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/c_smoke.c" -o "$out/c_smoke.wasm"
"$validate" --enable-memory64 "$out/c_smoke.wasm"
"$wt" -W memory64=y --argv0 c64 "$out/c_smoke.wasm" ok
"$wt" --argv0 c64 "$out/c_smoke.wasm" ok
"$cc" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/c_void_main.c" -o "$out/c_void_main.wasm"
run_both_wasmtime c_void_main "$out/c_void_main.wasm"
pass=$((pass + 1))

echo "==> Containers, aligned new/delete, and coalescing allocator reuse"
"$cxx" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/containers_alloc.cpp" -o "$out/containers_alloc.wasm"
run_both_wasmtime containers_alloc "$out/containers_alloc.wasm"
pass=$((pass + 1))

echo "==> std::print, std::println, std::format, stderr"
"$cxx" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/print_format.cpp" -o "$out/print_format.wasm"
run_both_wasmtime print_format "$out/print_format.wasm"
cat >"$out/print_format.expected.out" <<'EOF'
wasm64-print: ok deadbeef 3.25
formatted-classic: 12345 true
range: [1, 2, 3, 4]
EOF
printf 'wasm64-stderr: ok\n' >"$out/print_format.expected.err"
cmp -s "$out/print_format.m64.out" "$out/print_format.expected.out" ||
  fail "print_format: unexpected stdout: $(cat "$out/print_format.m64.out")"
cmp -s "$out/print_format.m64.err" "$out/print_format.expected.err" ||
  fail "print_format: unexpected stderr: $(cat "$out/print_format.m64.err")"
pass=$((pass + 1))

echo "==> chrono clocks, random_device, system_error, text_encoding::environment"
"$cxx" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/clock_random_env.cpp" -o "$out/clock_random_env.wasm"
run_both_wasmtime clock_random_env "$out/clock_random_env.wasm"
pass=$((pass + 1))

echo "==> charconv (int/float/double/long double), int128 builtins, ranges, optional/variant/expected"
"$cxx" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/core_charconv_ranges.cpp" -o "$out/core_charconv_ranges.wasm"
run_both_wasmtime core_charconv_ranges "$out/core_charconv_ranges.wasm"
pass=$((pass + 1))

echo "==> IEEE-754 binary128 (long double) and float/double <-> int128 builtins"
"$cxx" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/float128_builtins.cpp" -o "$out/float128_builtins.wasm"
run_both_wasmtime float128_builtins "$out/float128_builtins.wasm"
pass=$((pass + 1))

echo "==> RTTI, dynamic_cast, static-local, global ctors/dtors, atexit LIFO, argv"
"$cxx" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/abi_rtti_lifecycle.cpp" -o "$out/abi_rtti_lifecycle.wasm"
"$validate" --enable-memory64 "$out/abi_rtti_lifecycle.wasm"
"$wt" -W memory64=y --argv0 prog64 "$out/abi_rtti_lifecycle.wasm" alpha beta gamma >"$out/abi.m64.out"
"$wt" --argv0 prog64 "$out/abi_rtti_lifecycle.wasm" alpha beta gamma >"$out/abi.def.out"
cat >"$out/abi.expected.out" <<'EOF'
ctor:first
ctor:second
main:argc=4
static_local:init
atexit:two
atexit:one
atexit:nested
dtor:second
dtor:first
EOF
cmp -s "$out/abi.m64.out" "$out/abi.expected.out" ||
  fail "abi_rtti_lifecycle (-W memory64=y): unexpected stdout: $(cat "$out/abi.m64.out")"
cmp -s "$out/abi.def.out" "$out/abi.expected.out" ||
  fail "abi_rtti_lifecycle (default): unexpected stdout: $(cat "$out/abi.def.out")"
pass=$((pass + 1))

echo "==> ycxx_pal_abort death test (rc=134 + unreachable trap)"
"$cxx" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/abort_trap.cpp" -o "$out/abort_trap.wasm"
"$validate" --enable-memory64 "$out/abort_trap.wasm"
for mode in m64 def; do
  set +e
  if [ "$mode" = m64 ]; then
    "$wt" -W memory64=y "$out/abort_trap.wasm" >"$out/abort.$mode.out" 2>"$out/abort.$mode.err"
  else
    "$wt" "$out/abort_trap.wasm" >"$out/abort.$mode.out" 2>"$out/abort.$mode.err"
  fi
  rc=$?
  set -e
  [ "$rc" = 134 ] || fail "abort_trap ($mode): expected exit 134, got $rc"
  grep -q "wasm64-abort-check" "$out/abort.$mode.err" ||
    fail "abort_trap ($mode): missing abort message on stderr"
  grep -Fq 'wasm trap: wasm `unreachable` instruction executed' "$out/abort.$mode.err" ||
    fail "abort_trap ($mode): missing unreachable trap diagnostic on stderr"
done
pass=$((pass + 1))

echo "==> Negative compile test: absent 'threads' layer (std::thread)"
if "$cxx" -c "$repo/tests/wasm64/absent_thread.fail.cpp" -o "$out/absent_thread.o" 2>"$out/absent_thread.err"; then
  fail "absent_thread.fail.cpp unexpectedly compiled"
fi
grep -q "threads" "$out/absent_thread.err" ||
  fail "absent_thread.fail.cpp did not mention missing 'threads' layer: $(cat "$out/absent_thread.err")"
pass=$((pass + 1))

echo "==> Negative compile test: absent 'clib' layer (<iostream>)"
if "$cxx" -c "$repo/tests/wasm64/absent_iostream.fail.cpp" -o "$out/absent_iostream.o" 2>"$out/absent_iostream.err"; then
  fail "absent_iostream.fail.cpp unexpectedly compiled"
fi
grep -q "clib" "$out/absent_iostream.err" ||
  fail "absent_iostream.fail.cpp did not mention missing 'clib' layer: $(cat "$out/absent_iostream.err")"
pass=$((pass + 1))

cat >"$out/stdio_getenv_cmath.expected.out" <<'EOF'
fmt:ok:-42:-9000000000000:64:2a:3.25:Z
fputs:line
puts:line
EOF
printf 'err:stdio:7\n' >"$out/stdio_getenv_cmath.expected.err"

echo "==> Raw-WASI <cstdio>, std::getenv, and soft <cmath> (ycxx-c++)"
"$cxx" -O2 -Wall -Wextra -Werror -Wl,--fatal-warnings "$repo/tests/wasm64/stdio_getenv_cmath.cpp" -o "$out/stdio_getenv_cmath.wasm"
run_both_wasmtime stdio_getenv_cmath "$out/stdio_getenv_cmath.wasm" \
  --env TEST_KEY=hello=world --env EMPTY= --env FOO=1 --env FOOBAR=2
cmp -s "$out/stdio_getenv_cmath.m64.out" "$out/stdio_getenv_cmath.expected.out" ||
  fail "stdio_getenv_cmath: unexpected stdout: $(cat "$out/stdio_getenv_cmath.m64.out")"
cmp -s "$out/stdio_getenv_cmath.m64.err" "$out/stdio_getenv_cmath.expected.err" ||
  fail "stdio_getenv_cmath: unexpected stderr: $(cat "$out/stdio_getenv_cmath.m64.err")"
pass=$((pass + 1))

echo "==> Hosted wasm64-wasip1 without -ffreestanding or generated/include"
clang_bin=clang++-23
if ! command -v "$clang_bin" >/dev/null 2>&1; then
  clang_bin=clang++
fi
"$clang_bin" --target=wasm64-wasip1 -std=c++26 -O2 -Wall -Wextra -Werror \
  -nostdinc++ -fno-exceptions -isystem "$repo/include" \
  "$repo/tests/wasm64/stdio_getenv_cmath.cpp" \
  "$build_dir/libycxx.a" "$build_dir/libycxx-abi.a" "$build_dir/libycxx-wasi-crt.a" \
  -nostdlib -Wl,--entry=_start -Wl,-u,__ycxx_allocation_table_anchor -Wl,--fatal-warnings \
  -o "$out/stdio_getenv_cmath_hosted.wasm"
run_both_wasmtime stdio_getenv_cmath_hosted "$out/stdio_getenv_cmath_hosted.wasm" \
  --env TEST_KEY=hello=world --env EMPTY= --env FOO=1 --env FOOBAR=2
cmp -s "$out/stdio_getenv_cmath_hosted.m64.out" "$out/stdio_getenv_cmath.expected.out" ||
  fail "stdio_getenv_cmath_hosted: unexpected stdout: $(cat "$out/stdio_getenv_cmath_hosted.m64.out")"
cmp -s "$out/stdio_getenv_cmath_hosted.m64.err" "$out/stdio_getenv_cmath.expected.err" ||
  fail "stdio_getenv_cmath_hosted: unexpected stderr: $(cat "$out/stdio_getenv_cmath_hosted.m64.err")"
pass=$((pass + 1))

echo "wasm64-wasip1 suite: $pass/$pass checks passed (wasm-validate --enable-memory64 + wasmtime -W memory64=y + default wasmtime)"
