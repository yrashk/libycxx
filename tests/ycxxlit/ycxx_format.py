"""lit format for libycxx's own test suite (tests/ycxx).

  *.pass.cpp           compile, link, run; pass iff exit status 0
  *.compile.pass.cpp   must compile (-fsyntax-only)
  *.compile.fail.cpp   must fail to compile, for a reason other than a missing header

Optional directives:
  // FLAGS: <extra compiler flags>
  // FILES: <extra translation units, paths relative to the test file>  (*.pass.cpp only: compiled
                                          and linked into the test program)
  // ARCHIVE: <translation units>   (*.pass.cpp only) compiled to objects, put into a static
                                          archive (ar) and linked after the test's own objects
  // SHARED: <translation units>    (*.pass.cpp only) compiled and linked (-shared -fPIC, through
                                          the same wrapper, so with its own copy of a static
                                          library) into a shared library the program links to
  // UNSUPPORTED-SANITIZER: asan|ubsan|tsan[,...]  <reason>   not run under those sanitizers: for
                                          tests of what a sanitizer runtime replaces (asan's global
                                          allocation functions) or adds (its exported symbols)
  // XFAIL: gcc|clang|any  <reason>        an expected failure, for a reason outside the test's
                                          control that STATUS.md lists: a compiler bug, an ABI
                                          limit, a draft defect, a feature not implemented yet. The
                                          test is unchanged and reports XFAIL with the reason, or
                                          XPASS (a failure of the run) once it passes.
                                          (XFAIL-COMPILER: gcc|clang is the older spelling.) A
                                          suffix -linux or -darwin (`clang-darwin`) limits it to
                                          that OS (the OS feature of REQUIRES); XFAIL[<features>]:
                                          to the runs where that expression of lit features holds,
                                          as REQUIRES's (`XFAIL[!shared-linkage]: clang-darwin`)
  // COUNTERPART: libcxx:<path> libstdcxx:<path> [...]   the external tests, skipped there as
                                          tied to that library's internals, extensions or modes,
                                          whose standard subject this test covers (paths relative
                                          to libcxx/test/std and to the libstdc++ testsuite;
                                          anchored regexes, so `libstdcxx:23_containers/x/.*`
                                          links a directory). Not read by this format: the
                                          external formats report the link (ycxxlit/counterparts.py)
  // EXPECT-ERROR: <Python regex>   (*.compile.fail.cpp only; repeatable) the compiler's output
                                          (its diagnostics, not the command line) must match
                                          every such regex (re.search, multi-line), or the test
                                          fails and names the regexes that did not match: the
                                          test fails to compile for the reason it is about. The
                                          patterns name the standard library's entities as the
                                          standard does (std::span): a diagnostic that spells
                                          libycxx's inline ABI namespace (GCC: std::__y1::span,
                                          DECISIONS §20.4) is matched with it left out too
  // EXPECT-ERROR-GCC: <regex>, // EXPECT-ERROR-CLANG: <regex>   the same, for one compiler only
                                          (where the wording differs: GCC's "use of deleted
                                          function" is Clang's "call to deleted ...")
  // EXPECT-ERROR-GCC[exceptions]: <regex>   apply a diagnostic only when the bracketed lit
                                          feature expression holds (as in REQUIRES). For example,
                                          [!exceptions] checks the error handler path instead of
                                          an uncaught exception in constant evaluation.
  // REQUIRES: <features>   (repeatable) run only when the boolean expression of lit features
                                          (&&, ||, !, parentheses; a comma is &&) holds, else
                                          UNSUPPORTED. Features: libycxx (own-library runs), the
                                          compiler (gcc, clang), OS (linux, darwin), the sanitizers
                                          (asan, ubsan, tsan),
                                          hardened (lit param hardened=1: -DYCXX_HARDENED=1),
                                          extended-float32 (the compiler advertises float32_t),
                                          non-lockfree-long-double-atomic (the atomic fixture),
                                          exceptions and rtti (unless the run's cxxflags have
                                          -fno-exceptions / -fno-rtti)
  A *.pass.cpp program that exits with status 77 after printing a line "UNSUPPORTED: <reason>"
                                          is reported UNSUPPORTED with that reason: for what only
                                          the running program can find out, such as a named locale
                                          the C library lacks (support/named_locale.hpp)
  // MODULES: <names>              the test imports the standard or extension modules:
                                          they are built for this compiler and the test's flags
                                          (tests/ycxxlit/stdmodules.py, tools/ycxx-modules; cached)
                                          and the test is compiled with --std-modules. UNSUPPORTED,
                                          with the compiler's reason, when the compiler cannot build
                                          a module interface unit with these flags; a failure to
                                          build the modules is a FAIL
  // EXPECT-TERMINATE[: <regex>]   (*.pass.cpp only) the program must end abnormally, killed by
                                          SIGABRT, SIGTRAP or SIGILL (what abort() and
                                          __builtin_trap() raise: a hardened precondition's
                                          contract violation), not by a normal exit nor another
                                          signal; the optional regex must match its output
"""
import os, re, shutil, signal, tempfile
import lit.formats, lit.Test
from lit.BooleanExpression import BooleanExpression
from ycxxlit import stdmodules, transcript

FLAGS = re.compile(r'^//\s*FLAGS:(.*)$', re.M)
FILES = re.compile(r'^//\s*FILES:(.*)$', re.M)
ARCHIVE = re.compile(r'^//\s*ARCHIVE:(.*)$', re.M)
SHARED = re.compile(r'^//\s*SHARED:(.*)$', re.M)
XFAIL = re.compile(r'^//\s*XFAIL(?:-COMPILER)?(?:\[([^\]\n]*)\])?:\s*(gcc|clang|any)(?:-(linux|darwin|wasi))?\b(.*)$', re.M)
UNSUPPORTED_SAN = re.compile(r'^//\s*UNSUPPORTED-SANITIZER:\s*([\w,]+)(.*)$', re.M)
# libycxx's inline ABI namespace as GCC's diagnostics spell it (std::__y1::span).
ABI_NAMESPACE = re.compile(r'(?<=\bstd::)__y1::')
EXPECT_ERROR = re.compile(r'^//[ \t]*EXPECT-ERROR(?:-(GCC|CLANG))?(?:\[([^\]\n]*)\])?:[ \t]*(.*?)[ \t\r]*$', re.M)
REQUIRES = re.compile(r'^//\s*REQUIRES:(.*)$', re.M)
MODULES = re.compile(r'^//\s*MODULES:(.*)$', re.M)
EXPECT_TERMINATE = re.compile(r'^//\s*EXPECT-TERMINATE(?::\s*(.*?))?\s*$', re.M)
TERMINATING_SIGNALS = {signal.SIGABRT, signal.SIGTRAP, signal.SIGILL}
# wasmtime exits with 134 (128 + SIGABRT) for all Wasm traps; only an anchored trailing trap
# block ending in `unreachable` corresponds to abort()/__builtin_trap() (rejecting div0, OOB,
# null indirect call, normal exit, and spoofed guest output).
WASM_TRAP_STATUS = 128 + signal.SIGABRT
WASM_TRAP_BLOCK = re.compile(
    r'Error: failed to run main module `[^\n]*\n\s*Caused by:\n'
    r'(?:(?!Error: failed to run main module `)[\s\S])*?wasm trap: ([^\n]+)\s*\Z'
)
WASM_UNREACHABLE_TRAP = 'wasm `unreachable` instruction executed'
RUNTIME_UNSUPPORTED_STATUS = 77
RUNTIME_UNSUPPORTED = re.compile(r'^UNSUPPORTED:\s*(.*)$', re.M)


def signal_name(n):
    try:
        return signal.Signals(n).name
    except ValueError:
        return f'signal {n}'
MISSING = re.compile(r"fatal error: '?[\w./]+'?:? (file not found|No such file or directory)")


class YcxxFormat(lit.formats.FileBasedTest):
    def __init__(self, wrapper, compiler, base_flags, sanitizers=(), features=(), run_env=None,
                 *, compile_cmd=None, repo=None, runner=(), ar_cmd='ar', link_flags=()):
        # run_env: variables set for the test programs (a sanitizer's options), through env(1) on
        # the command line (or --env K=V for wasmtime), so that each transcript shows them.
        self.wrapper, self.compiler, self.base_flags = wrapper, compiler, base_flags
        self.compile_cmd = list(compile_cmd) if compile_cmd is not None else [wrapper, compiler]
        self.link_flags = list(link_flags)
        self.ar_cmd = ar_cmd
        if runner:
            prefix = list(runner)
            if run_env:
                env_args = [arg for k, v in run_env.items() for arg in ('--env', f'{k}={v}')]
                if '--' in prefix:
                    idx = prefix.index('--')
                    prefix = prefix[:idx] + env_args + prefix[idx:]
                else:
                    prefix += env_args
            self.run_prefix = prefix
        else:
            self.run_prefix = ['env'] + [f'{k}={v}' for k, v in run_env.items()] if run_env else []
        self.repo = repo if repo is not None else os.path.dirname(os.path.dirname(os.path.abspath(wrapper)))
        self.sanitizers = set(sanitizers)
        # A test program's time limit: 60 s, three times that under a sanitizer (ThreadSanitizer
        # slows programs down 5-15 times and adds a start-up to every process; the tests that
        # fork a child per failure point took 40 s of 60 under Clang's).
        self.run_timeout = 180 if self.sanitizers else 60
        self.features = set(features)

    def compile(self, args, cwd, expect=''):
        # Diagnostic wording and quotation marks must not depend on the caller's locale.
        # Apply this only to the compiler: test programs keep their original environment.
        return transcript.run('compile', ['env', 'LC_ALL=C'] + self.compile_cmd + args,
                              cwd, 300, expect)

    def execute(self, test, lit_config):
        src = open(test.getSourcePath(), encoding='utf-8').read()
        for m in UNSUPPORTED_SAN.finditer(src):
            if self.sanitizers & set(m.group(1).split(',')):
                return lit.Test.Result(lit.Test.UNSUPPORTED,
                                       f'not run with -fsanitize ({m.group(1)}):{m.group(2)}')
        for m in REQUIRES.finditer(src):
            expr = ' && '.join(f'({e.strip()})' for e in m.group(1).split(','))
            try:
                ok = BooleanExpression.evaluate(expr, self.features)
            except ValueError as e:
                return lit.Test.Result(lit.Test.FAIL, f'REQUIRES:{m.group(1)}: {e}')
            if not ok:
                return lit.Test.Result(lit.Test.UNSUPPORTED, f'REQUIRES:{m.group(1)} (features of this run: '
                                       f'{", ".join(sorted(self.features))})')
        result = self.run(test)
        xf = []
        for m in XFAIL.finditer(src):
            if m.group(2) not in (self.compiler, 'any') or m.group(3) not in (None, *self.features):
                continue
            if m.group(1) is not None:
                try:
                    expr = ' && '.join(f'({e.strip()})' for e in m.group(1).split(','))
                    if not m.group(1).strip() or not BooleanExpression.evaluate(expr, self.features):
                        continue
                except ValueError as e:
                    return lit.Test.Result(lit.Test.FAIL, f'XFAIL[{m.group(1)}]: {e}')
            xf.append(m)
        if xf:
            why = '; '.join(m.group(4).strip() for m in xf)
            if result.code == lit.Test.PASS:
                result.code = lit.Test.XPASS
                result.output = (result.output or '') + f'\nexpected to fail ({why}), but passed\n'
            elif result.code == lit.Test.FAIL:
                result.code = lit.Test.XFAIL
                result.output = (result.output or '') + f'\nexpected failure: {why}\n'
        return result

    def check_expected_errors(self, src, out):
        """A failed compile passes when its diagnostics match every EXPECT-ERROR regex that applies
        to this compiler. Matched against what the compiler printed: the transcript's first two
        lines (the command and its exit status) are left out, since the command names the test."""
        expected = []
        for m in EXPECT_ERROR.finditer(src):
            if m.group(1) not in (None, self.compiler.upper()):
                continue
            if m.group(2) is not None:
                try:
                    if not m.group(2).strip():
                        raise ValueError('empty feature expression')
                    expr = ' && '.join(f'({e.strip()})' for e in m.group(2).split(','))
                    if not BooleanExpression.evaluate(expr, self.features):
                        continue
                except ValueError as e:
                    return lit.Test.Result(lit.Test.FAIL, f'EXPECT-ERROR[{m.group(2)}]: {e}\n' + out)
            expected.append(m.group(3))
        if not expected:
            return lit.Test.Result(lit.Test.FAIL, 'failed to compile, but no EXPECT-ERROR pattern '
                                   f'applies to {self.compiler}\n' + out)
        if any(not rx for rx in expected):
            return lit.Test.Result(lit.Test.FAIL, 'EXPECT-ERROR: an empty pattern cannot identify '
                                   'the intended diagnostic\n' + out)
        diagnostics = out.split('\n', 2)[2] if out.count('\n') >= 2 else ''
        # GCC prints the inline ABI namespace (std::__y1::span, DECISIONS §20.4); Clang does not.
        plain = ABI_NAMESPACE.sub('', diagnostics)
        missed = []
        for rx in expected:
            try:
                if not re.search(rx, diagnostics, re.M) and not re.search(rx, plain, re.M):
                    missed.append(rx)
            except re.error as e:
                return lit.Test.Result(lit.Test.FAIL, f'EXPECT-ERROR: invalid regex {rx!r}: {e}\n' + out)
        if missed:
            return lit.Test.Result(lit.Test.FAIL, 'failed to compile, but not with the expected diagnostics; '
                                   'no match for:\n' + ''.join(f'  EXPECT-ERROR: {rx}\n' for rx in missed) + out)
        note = ''.join(f'[matched EXPECT-ERROR: {rx}]\n' for rx in expected)
        return lit.Test.Result(lit.Test.PASS, note + out)

    def check_terminated(self, rc, rx, out, ran):
        """EXPECT-TERMINATE: the program was killed by one of TERMINATING_SIGNALS (subprocess reports
        death by signal N as -N), or on WebAssembly trapped via `unreachable` (wasmtime exit 134),
        and printed what the optional regex asks for."""
        printed = ran.split('\n', 2)[2] if ran.count('\n') >= 2 else ''
        if 'wasm' in self.features:
            if rc != WASM_TRAP_STATUS:
                how = ('timed out' if rc is None else f'exited with status {rc}' if rc >= 0
                       else f'was killed by {signal_name(-rc)}')
                return lit.Test.Result(lit.Test.FAIL, 'expected abnormal termination (wasm unreachable trap); '
                                       f'the program {how}\n' + out)
            m = WASM_TRAP_BLOCK.search(printed)
            if not m:
                return lit.Test.Result(lit.Test.FAIL, 'expected abnormal termination (wasm unreachable trap); '
                                       f'exited with status {rc} without a wasmtime trap block\n' + out)
            trap = m.group(1).strip()
            if trap != WASM_UNREACHABLE_TRAP:
                return lit.Test.Result(lit.Test.FAIL, 'expected abnormal termination (wasm unreachable trap); '
                                       f'the program trapped with: {trap}\n' + out)
            guest_printed = printed[:m.start()]
            if rx and not re.search(rx, guest_printed, re.M):
                return lit.Test.Result(lit.Test.FAIL, 'terminated, but its output does not match '
                                       f'EXPECT-TERMINATE: {rx}\n' + out)
            return lit.Test.Result(lit.Test.PASS, '[terminated by wasm unreachable trap, as expected]\n' + out)
        if rc is None or rc >= 0 or -rc not in TERMINATING_SIGNALS:
            how = ('timed out' if rc is None else f'exited with status {rc}' if rc >= 0
                   else f'was killed by {signal_name(-rc)}')
            return lit.Test.Result(lit.Test.FAIL, 'expected abnormal termination (SIGABRT, SIGTRAP or SIGILL); '
                                   f'the program {how}\n' + out)
        if rx and not re.search(rx, printed, re.M):
            return lit.Test.Result(lit.Test.FAIL, 'terminated, but its output does not match '
                                   f'EXPECT-TERMINATE: {rx}\n' + out)
        return lit.Test.Result(lit.Test.PASS, f'[terminated by {signal_name(-rc)}, as expected]\n' + out)

    def run(self, test):
        path = test.getSourcePath()
        name = os.path.basename(path)
        src = open(path, encoding='utf-8').read()
        flags = list(self.base_flags)
        for m in FLAGS.finditer(src):
            flags += m.group(1).split()
        exec_dir = os.path.join(test.suite.exec_root, *test.path_in_suite[:-1])
        os.makedirs(exec_dir, exist_ok=True)
        if EXPECT_ERROR.search(src) and not name.endswith('.compile.fail.cpp'):
            return lit.Test.Result(lit.Test.FAIL, 'EXPECT-ERROR applies only to *.compile.fail.cpp tests')
        terminate = EXPECT_TERMINATE.search(src)
        if terminate and (not name.endswith('.pass.cpp') or name.endswith('.compile.pass.cpp')):
            return lit.Test.Result(lit.Test.FAIL, 'EXPECT-TERMINATE applies only to *.pass.cpp tests')
        modules = [n for m in MODULES.finditer(src) for n in m.group(1).split()]
        if modules:
            supported = ('std', 'std.compat', 'ycxx.extensions', 'ycxx.extensions.cstring', 'ycxx.extensions.functional')
            bad = [n for n in modules if n not in supported]
            if bad:
                return lit.Test.Result(lit.Test.FAIL,
                                       f'MODULES: unknown module(s) {" ".join(bad)} ({", ".join(supported)})')
            if 'wasm' in self.features:
                return lit.Test.Result(lit.Test.UNSUPPORTED,
                                       'MODULES: standard library modules are not yet supported on WebAssembly (#175)')
            if os.path.basename(self.wrapper) != 'ycxx-cxx':
                return lit.Test.Result(lit.Test.UNSUPPORTED, 'MODULES: libycxx\'s modules, not built for the '
                                       f'reference library ({os.path.basename(self.wrapper)})')
            status, mdir, out = stdmodules.ensure(self.repo, self.compiler, flags, test.suite.exec_root)
            if status == 'unsupported':
                return lit.Test.Result(lit.Test.UNSUPPORTED, out)
            if status == 'fail':
                return lit.Test.Result(lit.Test.FAIL, 'building the libycxx modules failed\n' + out)
            # Every compile of the test (FILES, ARCHIVE, SHARED too) may import them.
            flags = ['--std-modules=' + mdir] + flags
        tmp = tempfile.mkdtemp(prefix=name + '.', dir=exec_dir)
        try:
            if name.endswith('.compile.pass.cpp'):
                rc, out = self.compile(['-fsyntax-only', path] + flags, tmp)
                return lit.Test.Result(lit.Test.PASS if rc == 0 else lit.Test.FAIL, out)
            if name.endswith('.compile.fail.cpp'):
                rc, out = self.compile(['-fsyntax-only', path] + flags, tmp, '; must fail')
                if rc != 0 and MISSING.search(out):
                    return lit.Test.Result(lit.Test.FAIL, 'failed only because a header is missing\n' + out)
                if rc in (0, None):
                    return lit.Test.Result(lit.Test.FAIL, out or 'expected a compile error')
                return self.check_expected_errors(src, out)
            if name.endswith('.pass.cpp'):
                exe = os.path.join(tmp, 't.exe')
                def listed(rx):
                    return [os.path.normpath(os.path.join(os.path.dirname(path), f))
                            for m in rx.finditer(src) for f in m.group(1).split()]
                extra, out = listed(FILES), ''
                archived, shared = listed(ARCHIVE), listed(SHARED)
                if archived:
                    objs = []
                    for i, f in enumerate(archived):
                        obj = os.path.join(tmp, f'a{i}.o')
                        rc, o = self.compile(['-c', f, '-o', obj] + flags, tmp)
                        out += o
                        if rc != 0:
                            return lit.Test.Result(lit.Test.FAIL, 'COMPILE FAILED\n' + out)
                        objs.append(obj)
                    lib = os.path.join(tmp, 'libtest.a')
                    rc, o = transcript.run('archive', [self.ar_cmd, 'rcs', lib] + objs, tmp, 60)
                    out += o
                    if rc != 0:
                        return lit.Test.Result(lit.Test.FAIL, 'ARCHIVE FAILED\n' + out)
                    extra.append(lib)
                if shared:
                    so = os.path.join(tmp, 'libtestshared.so')
                    rc, o = self.compile(['-shared', '-fPIC'] + shared + ['-o', so] + flags, tmp)
                    out += o
                    if rc != 0:
                        return lit.Test.Result(lit.Test.FAIL, 'COMPILE FAILED\n' + out)
                    extra += [so, '-Wl,-rpath,' + tmp]
                rc, o = self.compile([path] + extra + ['-o', exe] + flags + self.link_flags, tmp)
                out += o
                if rc != 0:
                    return lit.Test.Result(lit.Test.FAIL, 'COMPILE FAILED\n' + out)
                rc, ran = transcript.run('run', self.run_prefix + [exe], tmp, self.run_timeout,
                                         '; must terminate' if terminate else '')
                if terminate:
                    return self.check_terminated(rc, terminate.group(1), out + ran, ran)
                if rc == RUNTIME_UNSUPPORTED_STATUS:
                    why = RUNTIME_UNSUPPORTED.search(ran)
                    if why:
                        return lit.Test.Result(lit.Test.UNSUPPORTED, why.group(1).strip() + '\n' + out + ran)
                return lit.Test.Result(lit.Test.PASS if rc == 0 else lit.Test.FAIL, out + ran)
            return lit.Test.Result(lit.Test.UNSUPPORTED, 'not a test file')
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
