# SPDX-License-Identifier: Apache-2.0
"""Independent S21 actual guarded integer and lexical scalar loan proof workload."""
import argparse
import json
import subprocess
import tempfile
import time
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk-root', type=Path, required=True)
    parser.add_argument('--strace', type=Path)
    parser.add_argument('--audit-log', type=Path)
    parser.add_argument('--without-process-audit', action='store_true')
    opts = parser.parse_args()
    assert opts.without_process_audit != bool(opts.strace), 'select exactly one audit mode'
    assert not opts.strace or opts.audit_log, '--strace requires --audit-log'
    sdk = opts.sdk_root.resolve(strict=True)
    compiler = (sdk / 'bin/cxc').resolve(strict=True)
    sysroot = (sdk / 'sysroot').resolve(strict=True)
    count = 0
    with tempfile.TemporaryDirectory(prefix='native-s21-rules-') as temp:
        d = Path(temp)
        profile = [str(compiler), '--backend=native', '--compile-device=cpu',
                   '--target=linux', '-std=c++23', f'--sysroot={sysroot}']
        if opts.audit_log:
            opts.audit_log.write_text('')

        def run(label, flags, *, expected=0, target=False):
            nonlocal count
            raw = list(map(str, flags)) if target else [*profile, *map(str, flags)]
            trace = d / f'{count}.strace'
            command = ([str(opts.strace), '-f', '-e', 'trace=execve', '-s', '4096', '-o', str(trace), *raw]
                       if opts.strace else raw)
            tick = time.monotonic_ns()
            result = subprocess.run(command, cwd=d, capture_output=True, timeout=120)
            elapsed = time.monotonic_ns() - tick
            count += 1
            print(f'{label}: rc={result.returncode} elapsed_ns={elapsed} stdout_bytes={len(result.stdout)} stderr_bytes={len(result.stderr)}', flush=True)
            if result.stderr:
                print(result.stderr.decode(errors='replace'), end='', flush=True)
            if opts.strace:
                with opts.audit_log.open('a') as audit:
                    audit.write(f'=== {label} ===\n' + trace.read_text())
                executed = [line for line in trace.read_text().splitlines() if 'execve(' in line and '= 0' in line]
                assert len(executed) == 1 and f'"{raw[0]}"' in executed[0], executed
            if expected == 'reject':
                assert result.returncode != 0, (raw, result.stdout, result.stderr)
            else:
                assert result.returncode == expected, (raw, result.returncode, result.stdout, result.stderr)
            return result

        def write(name, text):
            source = d / name
            source.write_text(text)
            return source

        def rows(path):
            return [json.loads(line) for line in path.read_text().splitlines() if line]

        # Each function uses actual input variables and source-level control
        # flow to prove the operation; a literal-only expression is not a
        # substitute for the new guarded runtime arithmetic rule.
        signed_guard = 'if (x < 0) return 0; if (x > 20) return 0; '
        div_guard = 'if (y < 1) return 0; if (y > 31) return 0; '
        shift_guard = 'if (y > 31u) return 0u; '
        specs = [
            ('add', 'int', 'int x', signed_guard, 'x + 3', '7', '10'),
            ('sub', 'int', 'int x', signed_guard, 'x - 3', '7', '4'),
            ('mul', 'int', 'int x', signed_guard, 'x * 2', '7', '14'),
            ('neg', 'int', 'int x', signed_guard, '-x', '7', '-7'),
            ('div', 'int', 'int x, int y', div_guard, 'x / y', '7, 2', '3'),
            ('mod', 'int', 'int x, int y', div_guard, 'x % y', '7, 2', '1'),
            ('shl', 'unsigned int', 'unsigned int x, unsigned int y', shift_guard, 'x << y', '3u, 2u', '12u'),
            ('bits', 'unsigned int', 'unsigned int x, unsigned int y', shift_guard, '(((x >> y) & 3u) ^ 1u) | 4u', '28u, 2u', '6u'),
        ]
        declarations, calls = [], []
        repeats = 16
        for i in range(repeats):
            for name, result, params, guard, expression, args, answer in specs:
                symbol = f'rule_{name}_{i:02}'
                declarations.append(f'{result} {symbol}({params}) {{ {guard}return {expression}; }}')
                calls.append(f'  if ({symbol}({args}) != {answer}) return 1;')
        loans = 32
        borrow = ['int borrow_rounds() {', '  int owner = 42;', '  int left = 0;', '  int right = 0;']
        for _ in range(loans):
            borrow += [
                '  { const int& a = owner; const int& b = owner; left = a; right = b; }',
                '  if (left != 42) return 2; if (right != 42) return 2;',
                '  { int& w = owner; w = 41; left = w; w = 42; }',
                '  if (left != 41) return 3; if (owner != 42) return 3;',
            ]
        borrow += ['  return owner;', '}']
        program = write('checked.cpp', '\n'.join(declarations + borrow + ['int main() {'] + calls +
                                                ['  if (borrow_rounds() != 42) return 4;', '  return 42;', '}']) + '\n')
        obj, safety = d / 'checked.o', d / 'checked.jsonl'
        run('actual-guarded-arithmetic-and-loans', ['--strict', '--stats', '-c', program, '-o', obj,
                                                   f'--safety-report={safety}'])
        proof = rows(safety)
        policy, = [r for r in proof if r.get('kind') == 'policy']
        result, = [r for r in proof if r.get('kind') == 'summary']
        assert policy['rulesScope'] == 'native-language-rules-v1' and policy['fullStrict'] is False, policy
        assert result['accepted'] is True and result['errors'] == result['unsafe'] == 0, result
        assert not any(r.get('kind') == 'diagnostic' for r in proof), proof
        assert all(result[k] is True for k in ('validatedLowIR', 'validatedMachine', 'validatedObject', 'validatedABI')), result
        assert result['functions'] == repeats * len(specs) + 2, result
        assert result['integerRuleFunctions'] == repeats * len(specs), result
        assert result['integerRuleChecks'] == result['integerRuleProved'] == repeats * (len(specs) + 3), result
        assert 0 < result['integerRuleStateCells'] <= result['integerRuleWorkSteps'] <= (1 << 20), result
        assert result['sharedLoanChecks'] == loans * 2 and result['exclusiveLoanChecks'] == loans, result
        assert result['lexicalLoanEnds'] == loans * 3 and result['mutableAliasWrites'] == loans * 2, result
        assert result['closedAliasReads'] == loans * 3, result
        assert obj.read_bytes()[:4] == b'\x7fELF' and result['objectBytes'] == obj.stat().st_size
        print('strict_rule_proof=' + json.dumps(result, sort_keys=True), flush=True)
        print(f'arithmetic_functions={repeats * len(specs)} loan_rounds={loans} proof_bytes={safety.stat().st_size} object_bytes={obj.stat().st_size}', flush=True)
        executable = d / 'valid'
        run('internal-link-valid', ['--linker=cxclinker', obj, '-o', executable])
        run('execute-checked-valid', [executable], expected=42, target=True)
        prior = obj.read_bytes()

        # Controlled source-only rejects. None is ever linked or executed;
        # each new diagnostic must agree with the actual Strict report.
        def reject(name, text, code, column, message, unsupported=False):
            bad = write(name + '.cpp', text + '\n')
            failure = run(name, ['--strict', '-c', bad, '-o', obj, f'--safety-report={safety}'], expected='reject')
            assert f'{bad}:1:{column} [{code}] {message}' in failure.stderr.decode(errors='replace'), (name, failure.stderr)
            assert obj.read_bytes() == prior, name
            report = rows(safety)
            summary, = [r for r in report if r.get('kind') == 'summary']
            assert summary['accepted'] is False and summary['errors'] > 0
            diagnostics = [r for r in report if r.get('kind') == 'diagnostic' and r.get('code') == code]
            assert len(diagnostics) == summary['errors'] == 1, report
            finding, = diagnostics
            assert Path(finding['file']) == bad and finding['line'] == 1 and finding['column'] == column, finding
            assert finding['message'] == message and finding['unsupported'] is unsupported, finding
            print('actual_rejection=' + json.dumps(diagnostics, sort_keys=True), flush=True)

        reject('overlap-shared-exclusive', 'int f() { int x = 42; const int& a = x; int& b = x; return a; }', 'CX2001', 50, 'conflicting live borrow', False)
        reject('mutation-while-shared', 'int f() { int x = 42; const int& a = x; x = 43; return a; }', 'CX2008', 41, 'mutation while a borrow is live', False)
        reject('direct-owner-while-exclusive', 'int f() { int x = 42; int& a = x; return x; }', 'CX2001', 42, 'owner access conflicts with a live exclusive borrow', False)
        reject('division-zero', 'int f(int x) { return x / 0; }', 'CX3004', 23, 'constant integer divisor is zero', False)
        reject('division-unproved', 'int f(int x, int y) { return x / y; }', 'CX3005', 30, 'integer division or remainder safety is unproved', True)
        reject('division-stale-assignment', 'int f(int x, int y) { if (y < 1) return 0; y = 0; return x / y; }', 'CX3004', 58, 'invalid integer division or remainder', False)
        reject('division-unsafe-join', 'int f(int x, int y, bool gate) { if (gate) { if (y < 1) return 0; } return x / y; }', 'CX3005', 76, 'integer division or remainder safety is unproved', True)
        reject('shift-count32', 'unsigned int f(unsigned int x) { return x << 32u; }', 'CX3006', 41, 'invalid shift count', False)
        reject('shift-unproved', 'unsigned int f(unsigned int x, unsigned int y) { return x << y; }', 'CX3007', 57, 'shift range or signed left shift safety is unproved', True)
        reject('signed-overflow', 'int f() { int x = 2147483647; return x + 1; }', 'CX3009', 38, 'signed integer arithmetic overflows', False)
        reject('signed-overflow-unproved', 'int f(int x) { return x + 1; }', 'CX3008', 23, 'signed integer range safety is unproved', True)
        reject('signed-division-overflow', 'int f() { int x = -2147483647 - 1; int y = -1; return x / y; }', 'CX3004', 55, 'invalid integer division or remainder', False)
        print(f'S21_NATIVE_STRICT_RULE_TRACE_PASS invocations={count} arithmetic_functions={repeats * len(specs)} lexical_rounds={loans} audit={"passed" if opts.strace else "not_requested"}', flush=True)


if __name__ == '__main__':
    main()
