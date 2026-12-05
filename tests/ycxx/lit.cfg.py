# libycxx's own conformance tests, written only from the working draft and cppreference.com.
#   tools/run-conformance ycxx gcc|clang [subdir...]
# With YCXX_STDLIB=libstdcxx (lit param stdlib=libstdcxx) the same tests build against the
# toolchain's libstdc++ instead (tools/ref-cxx): the reference runs of tests/ycxx/REFERENCE.md.
# Configurations (each with its own exec root, log and baseline, named by tools/run-conformance):
#   hardened=1         compile every test with -DYCXX_HARDENED=1 (run-time precondition checks;
#                      lit feature "hardened", which the death tests in precondition/ require)
#   cxxflags="..."     extra compiler flags appended to every test's, e.g. -fno-exceptions (lit
#                      feature "exceptions" is then absent), -fno-rtti ("rtti" absent), -O2
#   config=<name>      the short name of that configuration (exec root and log suffix)
#   sanitizer=<list>   asan, ubsan, tsan (comma-separated): compile the tests with them
#   libdir=<dir>       the libycxx build to link (tools/ycxx-cxx --libdir): for a sanitizer run,
#                      tools/run-conformance passes the build instrumented with the same
#                      sanitizers, build/<compiler>-<sanitizers> (DECISIONS §6.8)
#   linkage=shared     compile and link every test in shared mode (tools/ycxx-cxx --shared,
#                      DECISIONS §20; lit feature shared-linkage, else static-linkage)
import os, platform, re, shlex, shutil, subprocess, sys

repo = lit_config.params['repo']
compiler = lit_config.params.get('compiler', 'clang')
sanitizer = lit_config.params.get('sanitizer', '')
libdir = lit_config.params.get('libdir', '')
stdlib = lit_config.params.get('stdlib', 'ycxx')
linkage = lit_config.params.get('linkage', 'static')
if linkage not in ('static', 'shared'):
    lit_config.fatal(f'unknown linkage {linkage!r}')
hardened = lit_config.params.get('hardened', '0') not in ('', '0', 'false', 'no', 'off')
cxxflags = shlex.split(lit_config.params.get('cxxflags', ''))
config_name = lit_config.params.get('config', '')
if stdlib not in ('ycxx', 'libstdcxx'):
    lit_config.fatal(f'unknown stdlib {stdlib!r}')
if cxxflags and not config_name:
    lit_config.fatal('cxxflags needs a configuration name (lit param config=<name>; tools/run-conformance names one)')
reference = stdlib == 'libstdcxx'
is_wasm_target = compiler.startswith('wasm')

config.name = (f'libstdcxx-ref-{compiler}' if reference else f'libycxx-own-{compiler}')
config.test_source_root = os.path.join(repo, 'tests', 'ycxx')
config.test_exec_root = os.path.join(repo, 'build', ('lit-ref-libstdcxx-' if reference else 'lit-ycxx-') + compiler +
                                     ('-shared' if linkage == 'shared' else '') +
                                     (f'-{sanitizer.replace(",", "-")}' if sanitizer else '') +
                                     ('-hardened' if hardened else '') + (f'-{config_name}' if config_name else ''))
config.suffixes = ['.cpp']
config.excludes = ['support']

sys.path.insert(0, os.path.join(repo, 'tests'))
from ycxxlit.ycxx_format import YcxxFormat

flags = ['-I' + os.path.join(repo, 'tests', 'ycxx', 'support'), '-Wall', '-Wextra']
from ycxxlit import sanitizers
flags += sanitizers.compile_flags(sanitizers.parse(sanitizer))
if not is_wasm_target:
    if libdir:
        flags = ['--libdir=' + libdir] + flags
    if linkage == 'shared':
        flags = ['--shared'] + flags
if hardened:
    flags += ['-DYCXX_HARDENED=1']
flags += cxxflags

if is_wasm_target:
    if reference:
        lit_config.fatal('stdlib=libstdcxx is not supported for WebAssembly targets')
    if linkage == 'shared':
        lit_config.fatal('linkage=shared is not supported for WebAssembly targets')
    if sanitizer:
        lit_config.fatal('sanitizer is not supported for WebAssembly targets')
    wasm_build = libdir or os.path.join(repo, 'build', compiler)
    wrapper_path = os.path.join(wasm_build, 'bin', 'ycxx-c++')
    if not (os.path.isfile(wrapper_path) and os.access(wrapper_path, os.X_OK)):
        lit_config.fatal(f'WebAssembly compiler wrapper not found or not executable: {wrapper_path}')
    compile_cmd = [wrapper_path]
    format_compiler = 'clang'
    runner_bin = lit_config.params.get('runner') or os.environ.get('YCXX_WASMTIME') or 'wasmtime'
    if os.path.sep in runner_bin:
        if not (os.path.isfile(runner_bin) and os.access(runner_bin, os.X_OK)):
            lit_config.fatal(f'WebAssembly runner not found or not executable: {runner_bin}')
    elif not shutil.which(runner_bin):
        lit_config.fatal(f'WebAssembly runner {runner_bin!r} not found on PATH (set YCXX_WASMTIME or install wasmtime)')
    runner = [runner_bin]
    if compiler.startswith('wasm64'):
        runner += ['-W', 'memory64=y']
    runner += ['--dir=.', '--dir=.::/tmp', '--env', 'TMPDIR=/tmp', '--']
    ar_cmd = shutil.which('llvm-ar-23') or shutil.which('llvm-ar') or 'ar'
    # wasm-ld's default stack is 64 KiB; give test executables 4 MiB so deep value-type tests
    # (e.g. mersenne_twister_engine at -O0) do not overflow linear memory.
    link_flags = ('-Wl,-z,stack-size=4194304',)
else:
    wrapper = 'ref-cxx' if reference else 'ycxx-cxx'
    wrapper_path = os.path.join(repo, 'tools', wrapper)
    compile_cmd = [wrapper_path, compiler]
    format_compiler = compiler
    runner = ()
    ar_cmd = 'ar'
    link_flags = ()

# Target triple & preprocessor probes.
triple = ''
if is_wasm_target:
    triple_probe = subprocess.run(compile_cmd + ['-dumpmachine'], capture_output=True, text=True, timeout=30)
    if triple_probe.returncode:
        lit_config.fatal('cannot detect target triple:\n' + triple_probe.stderr)
    triple = triple_probe.stdout.strip()
is_wasm = is_wasm_target or triple.startswith('wasm')
is_wasi = is_wasm and 'wasi' in triple

if is_wasm:
    target_features = {'wasm'}
    if triple.startswith('wasm32') or compiler.startswith('wasm32'):
        target_features.add('wasm32')
    elif triple.startswith('wasm64') or compiler.startswith('wasm64'):
        target_features.add('wasm64')
    if is_wasi:
        target_features.add('wasi')
else:
    target_features = {platform.system().lower()}

features = {format_compiler, f'{linkage}-linkage'} | target_features | set(sanitizer.split(',') if sanitizer else ())
if not reference:
    features.add('libycxx')
if hardened:
    features.add('hardened')

# A negative test of extended floating-point arguments needs the actual type. A compiler's
# absence of that type is not evidence that the library rejected an extended-type operation.
# Also detect __cpp_exceptions, __cpp_rtti, and hosted layer switches (_YCXX_LAYER_*) from
# the actual compiler configuration.
probe_src = '#include <stdfloat>\n' if reference else '#include <stdfloat>\n#include <ycxx/config.hpp>\n'
macro_probe = subprocess.run(compile_cmd + ['-dM', '-E', '-x', 'c++', '-'] + flags,
                             input=probe_src, capture_output=True, text=True, timeout=30)
if macro_probe.returncode:
    lit_config.fatal('cannot detect compiler/target features:\n' + macro_probe.stderr)
macros = macro_probe.stdout
if re.search(r'^#define __cpp_exceptions\b', macros, re.M):
    features.add('exceptions')
if re.search(r'^#define __cpp_rtti\b', macros, re.M):
    features.add('rtti')
if '__STDCPP_FLOAT32_T__' in macros:
    features.add('extended-float32')

# Hosted platform capabilities (always enabled on default Linux/macOS runs; registered in
# tools/trust/default-features.txt).
def layer_enabled(name):
    return not re.search(rf'^#define _YCXX_LAYER_{name}\s+0$', macros, re.M)

if layer_enabled('THREADS'):
    features.add('threads')
if layer_enabled('FILESYSTEM'):
    features.add('filesystem')
if layer_enabled('TZDB'):
    features.add('tzdb')
if not is_wasm and layer_enabled('DEBUG'):
    features.add('stacktrace')
if not is_wasm:
    features.update({'posix-process', 'shared-libs', 'fenv-rounding'})
if not is_wasi:
    features.update({'csetjmp', 'csignal'})
if not re.search(r'^#define _YCXX_LAYER_CLIB\s+1$', macros, re.M):
    features.add('freestanding-in-hosted')

# Volatile arithmetic deprecation tests need an arithmetic atomic type that is not always
# lock-free. In particular, 16-byte long double is lock-free on some AArch64 toolchains.
atomic_probe = subprocess.run(compile_cmd + ['-fsyntax-only', '-x', 'c++', '-'] + flags,
                              input='#include <atomic>\nstatic_assert(!std::atomic<long double>::is_always_lock_free);\n',
                              capture_output=True, text=True, timeout=30)
if atomic_probe.returncode == 0:
    features.add('non-lockfree-long-double-atomic')
config.available_features = features

# The sanitizers' options, set on each test program's command line (its transcript): for
# ThreadSanitizer the suppressions (tests/ycxx/tsan.supp, each with its reason) and
# allocator_may_return_null=1 (tests/ycxxlit/sanitizers.py).
run_env = sanitizers.run_env(sanitizers.parse(sanitizer), os.path.join(repo, 'tests', 'ycxx'))

# Journaled: every finished test's result is kept even if the run is stopped (Ctrl-C).
from ycxxlit.journal import Journaled
config.test_format = Journaled(YcxxFormat(wrapper_path, format_compiler, flags,
                                          sanitizer.split(',') if sanitizer else (), features, run_env,
                                          compile_cmd=compile_cmd, repo=repo, runner=runner,
                                          ar_cmd=ar_cmd, link_flags=link_flags))
