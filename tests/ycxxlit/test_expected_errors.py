"""Regression tests for the negative compilation oracle (requires the suite's lit package)."""
import unittest

import lit.Test
from ycxxlit.ycxx_format import YcxxFormat


class ExpectedErrorsTests(unittest.TestCase):
    def check(self, source, diagnostics, compiler='gcc', command='test.cpp', features=()):
        fmt = YcxxFormat('ycxx-cxx', compiler, [], features=features)
        return fmt.check_expected_errors(source, f'$ {command}\n[compile: exit 1]\n{diagnostics}')

    def test_no_directive_cannot_accept_an_unrelated_failure(self):
        result = self.check('', 'error: unrelated declaration')
        self.assertEqual(result.code, lit.Test.FAIL)
        self.assertIn('no EXPECT-ERROR pattern applies to gcc', result.output)

    def test_other_compilers_directive_does_not_supply_an_oracle(self):
        result = self.check('// EXPECT-ERROR-GCC: deleted constructor',
                            'error: unrelated declaration', compiler='clang')
        self.assertEqual(result.code, lit.Test.FAIL)
        self.assertIn('no EXPECT-ERROR pattern applies to clang', result.output)

    def test_empty_pattern_is_not_a_diagnostic(self):
        self.assertEqual(self.check('// EXPECT-ERROR: ', 'error: unrelated').code, lit.Test.FAIL)

    def test_empty_pattern_cannot_use_the_next_source_line_as_an_oracle(self):
        source = '// EXPECT-ERROR:\nint unrelated;\n'
        result = self.check(source, 'error: invalid declaration\nint unrelated;')
        self.assertEqual(result.code, lit.Test.FAIL)
        self.assertIn('empty pattern', result.output)

    def test_empty_pattern_before_another_directive_is_still_empty(self):
        source = '// EXPECT-ERROR: \t\n// EXPECT-ERROR-GCC: deleted constructor\n'
        result = self.check(source, 'error: deleted constructor')
        self.assertEqual(result.code, lit.Test.FAIL)
        self.assertIn('empty pattern', result.output)

    def test_every_applicable_pattern_must_match(self):
        source = '// EXPECT-ERROR: deleted constructor\n// EXPECT-ERROR-GCC: dangling reference'
        self.assertEqual(self.check(source, 'error: deleted constructor').code, lit.Test.FAIL)
        self.assertEqual(self.check(source, 'error: deleted constructor\nnote: dangling reference').code,
                         lit.Test.PASS)

    def test_unrelated_failure_cannot_match_the_expected_rejection(self):
        self.assertEqual(self.check('// EXPECT-ERROR: deleted constructor',
                                    'error: unknown variable').code, lit.Test.FAIL)

    def test_command_text_is_not_diagnostic_evidence(self):
        self.assertEqual(self.check('// EXPECT-ERROR: deleted constructor',
                                    'error: unknown variable', command='deleted constructor.cpp').code,
                         lit.Test.FAIL)

    def test_invalid_regex_is_a_test_failure(self):
        result = self.check('// EXPECT-ERROR: [', 'error: deleted constructor')
        self.assertEqual(result.code, lit.Test.FAIL)
        self.assertIn('invalid regex', result.output)

    def test_compiler_specific_wording_and_shared_pattern(self):
        source = ('// EXPECT-ERROR: constructor\n// EXPECT-ERROR-GCC: use of deleted function\n'
                  '// EXPECT-ERROR-CLANG: call to deleted constructor')
        self.assertEqual(self.check(source, 'error: use of deleted function constructor').code, lit.Test.PASS)
        self.assertEqual(self.check(source, 'error: call to deleted constructor', compiler='clang').code,
                         lit.Test.PASS)

    def test_exception_configuration_selects_its_diagnostic(self):
        source = ('// EXPECT-ERROR-GCC[exceptions]: uncaught exception\n'
                  '// EXPECT-ERROR-GCC[!exceptions]: non-constexpr error handler')
        self.assertEqual(self.check(source, 'error: uncaught exception', features=['exceptions']).code,
                         lit.Test.PASS)
        self.assertEqual(self.check(source, 'error: non-constexpr error handler').code, lit.Test.PASS)
        self.assertEqual(self.check(source, 'error: uncaught exception').code, lit.Test.FAIL)
        self.assertEqual(self.check(source, 'error: non-constexpr error handler',
                                    features=['exceptions']).code, lit.Test.FAIL)

    def test_conditional_diagnostic_still_requires_the_specific_reason(self):
        source = ('// EXPECT-ERROR[!exceptions]: non-constexpr error handler\n'
                  '// EXPECT-ERROR[!exceptions]: invalid presentation type')
        self.assertEqual(self.check(source, 'error: non-constexpr error handler\n'
                                    'note: invalid presentation type').code, lit.Test.PASS)
        self.assertEqual(self.check(source, 'error: non-constexpr error handler\n'
                                    'note: unmatched brace').code, lit.Test.FAIL)

    def test_feature_expression_and_compiler_both_apply(self):
        source = ('// EXPECT-ERROR-GCC[exceptions && !asan]: gcc error\n'
                  '// EXPECT-ERROR-CLANG[exceptions]: clang error')
        self.assertEqual(self.check(source, 'gcc error', features=['exceptions']).code, lit.Test.PASS)
        self.assertEqual(self.check(source, 'gcc error', features=['exceptions', 'asan']).code,
                         lit.Test.FAIL)
        self.assertEqual(self.check(source, 'gcc error', compiler='clang', features=['exceptions']).code,
                         lit.Test.FAIL)

    def test_invalid_or_empty_feature_expression_fails(self):
        for expr in ('', 'exceptions &&'):
            with self.subTest(expr=expr):
                result = self.check(f'// EXPECT-ERROR[{expr}]: error', 'error')
                self.assertEqual(result.code, lit.Test.FAIL)
                self.assertIn('EXPECT-ERROR[', result.output)

    def test_comma_is_conjunction_as_in_requires(self):
        source = '// EXPECT-ERROR[exceptions, !asan]: error'
        self.assertEqual(self.check(source, 'error', features=['exceptions']).code, lit.Test.PASS)
        self.assertEqual(self.check(source, 'error', features=['exceptions', 'asan']).code, lit.Test.FAIL)


class TerminatedOracleTests(unittest.TestCase):
    WASMTIME_UNREACHABLE = (
        'Error: failed to run main module `t.exe`\n\n'
        'Caused by:\n'
        '    0: failed to invoke command default\n'
        '    1: error while executing at wasm backtrace:\n'
        '           0: 0x1234 - t.exe!abort\n'
        '    2: wasm trap: wasm `unreachable` instruction executed\n'
    )

    def run_check(self, rc, printed, rx=None, features=()):
        fmt = YcxxFormat('ycxx-cxx', 'clang', [], features=features)
        ran = f'$ t.exe\n[run: exit {rc}, 0.01s; must terminate]\n{printed}'
        return fmt.check_terminated(rc, rx, ran, ran)

    def test_native_terminating_signals_pass(self):
        import signal
        for sig in (signal.SIGABRT, signal.SIGTRAP, signal.SIGILL):
            with self.subTest(sig=sig):
                res = self.run_check(-sig, 'about to violate\n', rx='about to violate', features=['linux'])
                self.assertEqual(res.code, lit.Test.PASS)

    def test_native_rejects_non_terminating_exits_and_signals(self):
        import signal
        for rc in (0, 1, 134, None, -signal.SIGSEGV, -signal.SIGFPE):
            with self.subTest(rc=rc):
                res = self.run_check(rc, 'about to violate\n', features=['linux'])
                self.assertEqual(res.code, lit.Test.FAIL)

    def test_wasm_unreachable_trap_passes_and_matches_guest_output(self):
        res = self.run_check(134, 'about to violate: vec\n' + self.WASMTIME_UNREACHABLE,
                             rx='about to violate', features=['wasm', 'wasm32', 'wasi'])
        self.assertEqual(res.code, lit.Test.PASS)
        res_no_rx = self.run_check(134, self.WASMTIME_UNREACHABLE, rx=None, features=['wasm', 'wasi'])
        self.assertEqual(res_no_rx.code, lit.Test.PASS)

    def test_wasm_regex_cannot_match_wasmtime_backtrace(self):
        res = self.run_check(134, 'quiet guest\n' + self.WASMTIME_UNREACHABLE,
                             rx='wasm backtrace|abort', features=['wasm', 'wasi'])
        self.assertEqual(res.code, lit.Test.FAIL)

    def test_wasm_rejects_other_traps(self):
        for trap in ('integer divide by zero', 'out of bounds memory access', 'uninitialized element'):
            with self.subTest(trap=trap):
                printed = (
                    'about to violate\n'
                    'Error: failed to run main module `t.exe`\n\n'
                    'Caused by:\n'
                    f'    2: wasm trap: {trap}\n'
                )
                res = self.run_check(134, printed, rx='about to violate', features=['wasm', 'wasi'])
                self.assertEqual(res.code, lit.Test.FAIL)
                self.assertIn(trap, res.output)

    def test_wasm_rejects_normal_exits_spoofed_output_and_timeout(self):
        for rc, printed in (
            (0, 'about to violate\n'),
            (1, 'about to violate\n'),
            (1, 'Error: failed to run main module `t.exe`\n    2: exit with invalid exit status outside of [0..126)\n'),
            (134, 'about to violate\nwasm trap: wasm `unreachable` instruction executed\n'),
            (134, self.WASMTIME_UNREACHABLE + '\ntrailing spoofed line\n'),
            (None, 'about to violate\n'),
        ):
            with self.subTest(rc=rc):
                res = self.run_check(rc, printed, features=['wasm', 'wasi'])
                self.assertEqual(res.code, lit.Test.FAIL)

    def test_wasm_guest_output_without_trailing_newline(self):
        res = self.run_check(134, 'no_newline_msg' + self.WASMTIME_UNREACHABLE,
                             rx='no_newline_msg', features=['wasm', 'wasm32', 'wasi'])
        self.assertEqual(res.code, lit.Test.PASS)
        res_leak = self.run_check(134, 'no_newline_msg' + self.WASMTIME_UNREACHABLE,
                                  rx='wasm backtrace|failed to run main module', features=['wasm', 'wasi'])
        self.assertEqual(res_leak.code, lit.Test.FAIL)

    def test_wasm_anchors_to_final_trap_block_preserving_guest_output(self):
        fake_prefix = 'Error: failed to run main module `fake`\nREAL_MSG\n'
        res = self.run_check(134, fake_prefix + self.WASMTIME_UNREACHABLE,
                             rx='REAL_MSG', features=['wasm', 'wasm32', 'wasi'])
        self.assertEqual(res.code, lit.Test.PASS)
        fake_full = self.WASMTIME_UNREACHABLE + 'REAL_MSG_AFTER_FAKE\n'
        res_after_full = self.run_check(134, fake_full + self.WASMTIME_UNREACHABLE,
                                        rx='REAL_MSG_AFTER_FAKE', features=['wasm', 'wasi'])
        self.assertEqual(res_after_full.code, lit.Test.PASS)
        div0_trap = (
            'Error: failed to run main module `t.exe`\n\n'
            'Caused by:\n'
            '    2: wasm trap: integer divide by zero\n'
        )
        res_spoof = self.run_check(134, self.WASMTIME_UNREACHABLE + div0_trap,
                                   features=['wasm', 'wasi'])
        self.assertEqual(res_spoof.code, lit.Test.FAIL)
        self.assertIn('integer divide by zero', res_spoof.output)

    def test_wasm_xfail_os_suffix_and_runner_env(self):
        from ycxxlit.ycxx_format import XFAIL
        m = XFAIL.search('// XFAIL: any-wasi wasi-libc lacks tmpfile (#175)\n')
        self.assertIsNotNone(m)
        self.assertEqual((m.group(2), m.group(3)), ('any', 'wasi'))
        fmt = YcxxFormat('ycxx-c++', 'clang', [], features=['wasm', 'wasi'],
                         run_env={'FOO': 'bar'},
                         runner=['wasmtime', '--dir=.', '--'])
        self.assertEqual(fmt.run_prefix, ['wasmtime', '--dir=.', '--env', 'FOO=bar', '--'])


if __name__ == '__main__':
    unittest.main()
