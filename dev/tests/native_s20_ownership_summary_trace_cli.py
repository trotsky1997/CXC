# SPDX-License-Identifier: Apache-2.0
"""Independent same-invocation S20 readonly borrow summary and Native execution."""
import argparse
from collections import Counter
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
    args = parser.parse_args()
    assert args.without_process_audit != bool(args.strace), 'select exactly one audit mode'
    assert not args.strace or args.audit_log, '--strace requires --audit-log'
    sdk = args.sdk_root.resolve(strict=True)
    compiler = (sdk / 'bin/cxc').resolve(strict=True)
    sysroot = (sdk / 'sysroot').resolve(strict=True)
    count = 0
    with tempfile.TemporaryDirectory(prefix='native-s20-summary-') as temp:
        d = Path(temp)
        profile = [str(compiler), '--backend=native', '--compile-device=cpu',
                   '--target=linux', '-std=c++23', f'--sysroot={sysroot}']
        if args.audit_log:
            args.audit_log.write_text('')

        def run(label, flags, *, expected=0, target=False):
            nonlocal count
            raw = list(map(str, flags)) if target else [*profile, *map(str, flags)]
            trace = d / f'{count}.strace'
            cmd = ([str(args.strace), '-f', '-e', 'trace=execve', '-s', '4096', '-o', str(trace), *raw]
                   if args.strace else raw)
            tick = time.monotonic_ns()
            result = subprocess.run(cmd, cwd=d, capture_output=True, timeout=120)
            elapsed = time.monotonic_ns() - tick
            count += 1
            print(f'{label}: rc={result.returncode} elapsed_ns={elapsed} stdout_bytes={len(result.stdout)} stderr_bytes={len(result.stderr)}', flush=True)
            if result.stderr:
                print(result.stderr.decode(errors='replace'), end='', flush=True)
            if args.strace:
                with args.audit_log.open('a') as audit:
                    audit.write(f'=== {label} ===\n' + trace.read_text())
                executed = [line for line in trace.read_text().splitlines() if 'execve(' in line and '= 0' in line]
                assert len(executed) == 1 and f'"{raw[0]}"' in executed[0], executed
            if expected == 'reject':
                assert result.returncode != 0, (raw, result.stdout, result.stderr)
            else:
                assert result.returncode == expected, (raw, result.returncode, result.stdout, result.stderr)
            return result

        def source(name, text):
            path = d / name
            path.write_text(text)
            return path

        first_text = ('static int local_read(const int& x) noexcept { return x; }\n'
                      'extern "C" int read_value(const int& x) noexcept { return local_read(x); }\n')
        first = source('first.cpp', first_text)
        middle = source('middle.cpp', 'extern "C" int read_value(const int& x) noexcept;\n'
                        'extern "C" int relay(const int& x) noexcept { return read_value(x); }\n')
        repeat = 256
        consumer_text = ('extern "C" int relay(const int& x) noexcept;\nint main() {\n'
                         '  const int owner = 42;\n' + ''.join(
                             f'  int value_{i:03d} = relay(owner);\n' for i in range(repeat)) +
                         f'  return value_{repeat - 1:03d};\n}}\n')
        consumer = source('consumer.cpp', consumer_text)
        obj, safety, facts = (d / n for n in ('combined.o', 'strict.jsonl', 'ownership.json'))

        def compile_group(name, sources, *, expected=0, out=obj, own=facts, safe=safety):
            return run(name, ['--strict', '--strict-program', '--stats', '-c', *sources, '-o', out,
                              f'--safety-report={safe}', f'--ownership-facts={own}'], expected=expected)

        compile_group('closed-three-source-borrow-graph', [first, middle, consumer])
        report = json.loads(facts.read_bytes())
        assert report['schema'] == 'cxc.native-ownership-facts.v1' and report['scope'] == 'native-interprocedural-ownership-v1'
        assert report['accepted'] is True and report['target'] == 'linux-x64' and report['cxxEdition'] == 23
        assert report['bodySafety'] == 'proved-closed-source'
        assert list(map(Path, report['sources'])) == [first, middle, consumer], report['sources']
        assert Path(report['object']) == obj and report['objectBytes'] == obj.stat().st_size
        assert obj.read_bytes()[:4] == b'\x7fELF'
        work = report['work']
        assert work['translationUnits'] == 3 and work['functions'] == 4, work
        assert work['edges'] == repeat + 2 and work['crossUnitEdges'] == repeat + 1, work
        assert work['summaryBuilds'] == 4 and work['summaryReuses'] == work['edges'], work
        assert work['borrowParameterChecks'] == 3 and work['borrowArgumentChecks'] == repeat + 2, work
        assert work['borrowForwardChecks'] == 2 and work['borrowReadChecks'] == 1, work
        records = {row['symbolId']: row for row in report['functions']}
        assert len(records) == len(report['functions']) == 4, report['functions']
        by_name = {row['name']: row for row in records.values()}
        local, = [row for row in records.values() if 'local_read' in row['name']]
        read, relay, main_record = [by_name[n] for n in ('read_value', 'relay', 'main')]
        assert all(row['result'] == 1 for row in records.values())
        assert all(row['parameters'] == [5] and row['noexcept'] is True for row in (local, read, relay)), records
        assert main_record['parameters'] == []
        assert (local['unitIndex'], read['unitIndex'], relay['unitIndex'], main_record['unitIndex']) == (0, 0, 1, 2), records
        graph = Counter((row['caller'], row['callee']) for row in report['edges'])
        assert graph == Counter({(read['symbolId'], local['symbolId']): 1,
                                 (relay['symbolId'], read['symbolId']): 1,
                                 (main_record['symbolId'], relay['symbolId']): repeat}), graph
        print('ownership_work=' + json.dumps(work, sort_keys=True), flush=True)
        print(f'ownership_report_bytes={facts.stat().st_size} safety_bytes={safety.stat().st_size} object_bytes={obj.stat().st_size}', flush=True)
        print('ownership_report=' + json.dumps(report, sort_keys=True), flush=True)
        safe_rows = [json.loads(row) for row in safety.read_text().splitlines() if row]
        assert safe_rows and not any(row.get('kind') == 'diagnostic' for row in safe_rows), safe_rows
        validated, = [row for row in safe_rows if row.get('kind') == 'summary']
        assert validated['accepted'] is True and validated['errors'] == 0, validated
        assert all(validated[key] is True for key in ('validatedLowIR', 'validatedMachine', 'validatedObject', 'validatedABI')), validated
        print('strict_validation=' + json.dumps(validated, sort_keys=True), flush=True)
        exe = d / 'valid'
        run('internal-link-proved-group', ['--linker=cxclinker', obj, '-o', exe])
        run('execute-proved-group', [exe], expected=42, target=True)
        old_obj, old_facts = obj.read_bytes(), facts.read_bytes()

        def reject(name, sources, *, required, site=None, code=None, message=None, diagnostic_count=None):
            result = compile_group(name, sources, expected='reject')
            diagnostic = result.stderr.decode(errors='replace')
            assert required in diagnostic, (name, required, diagnostic)
            assert obj.read_bytes() == old_obj and facts.read_bytes() == old_facts, name
            if site is not None:
                path, line, column = site
                assert f'{path}:{line}:{column} [{code}] {message}' in diagnostic, diagnostic
                rows = [json.loads(row) for row in safety.read_text().splitlines() if row]
                records = [row for row in rows if row.get('kind') == 'diagnostic']
                assert any(row['file'] == str(path) and row['line'] == line and row['column'] == column
                           and row['code'] == code and message in row['message'] for row in records), records
                summ, = [row for row in rows if row.get('kind') == 'summary']
                assert summ['accepted'] is False and summ['errors'] == len(records) >= 1, summ
                if diagnostic_count is not None:
                    assert len(records) == diagnostic_count, records
                print(f'actual_diagnostic={path.name}:{line}:{column} {code} report_count={len(records)}', flush=True)
            print(f'actual_reject={name} rejected_without_publication=true', flush=True)
            return result

        # Reuse exists only inside the completed source invocation. Mutating a
        # real prior producer at exactly the same pathname must recheck its
        # body, not reuse the earlier successful object or summary.
        first.write_text('static int local_read(const int& x) noexcept { int unset; return unset; }\n'
                         'extern "C" int read_value(const int& x) noexcept { return local_read(x); }\n')
        reject('changed-producer', [first, middle, consumer], required='CXN1003',
               site=(first, 1, 66), code='CXN1003', message='possibly uninitialized scalar read: unset')
        first.write_text(first_text)
        # A source-only group cannot consume a prior binary as checked body.
        untrusted = d / 'untrusted-provider.o'
        untrusted.write_bytes(old_obj)  # genuine earlier output, distinct path, no alias confound
        reject('untrusted-existing-object', [untrusted, middle, consumer], required='Native Strict program accepts only explicit C++ sources')
        # Prior sources must actually establish summary provenance in order.
        reject('consumer-before-provider', [consumer, first, middle], required='CXN0001',
               site=(consumer, 4, 19), code='CXN0001', message='call target has no verified same-TU body or earlier in-process summary',
               diagnostic_count=64)
        missing = source('missing.cpp', 'extern "C" int missing(const int& x) noexcept;\n'
                         'int main() { const int owner = 42; return missing(owner); }\n')
        reject('unknown-checked-callee', [first, missing], required='CXN0001',
               site=(missing, 2, 43), code='CXN0001', message='call target has no verified same-TU body or earlier in-process summary')
        mismatch = source('mismatch.cpp', 'extern "C" int read_value(const unsigned int& x) noexcept;\n'
                          'int main() { const unsigned int owner = 42u; return read_value(owner); }\n')
        reject('mismatched-typed-signature', [first, mismatch], required='CXN0001',
               site=(mismatch, 2, 53), code='CXN0001', message='call target has no verified same-TU body or earlier in-process summary')
        temporary = source('temporary.cpp', 'extern "C" int read_value(const int& x) noexcept;\n'
                           'int main() { return read_value(42); }\n')
        reject('temporary-borrow', [first, temporary], required='borrow call requires an active initialized immutable scalar owner or checked readonly parameter',
               site=(temporary, 2, 32), code='CXN0001', message='borrow call requires an active initialized immutable scalar owner or checked readonly parameter')
        escaping = source('escape.cpp', 'extern "C" const int& read_value(const int& x) noexcept { return x; }\n')
        escape_caller = source('escape-caller.cpp', 'extern "C" const int& read_value(const int& x) noexcept;\n'
                               'int main() { const int owner = 42; return read_value(owner); }\n')
        reject('unsupported-borrow-return', [escaping, escape_caller], required='CXN0001',
               site=(escaping, 1, 66), code='CXN0001', message='reference return origin outside native lexical coverage')
        recursive = source('recursive.cpp', 'extern "C" int read_value(const int& x) noexcept { return read_value(x); }\n')
        reject('recursive-graph', [recursive, middle, consumer], required='recursive call graph outside native scalar scope',
               site=(recursive, 1, 59), code='CXN0001', message='recursive call graph outside native scalar scope')
        # Ordinary small files, distinct source paths, checked source-count
        # budget only. No execution or huge allocations on the negative route.
        excess = [source(f'excess-{i:02}.cpp', f'extern "C" int distinct_{i:02}(int x) noexcept {{ return x; }}\n')
                  for i in range(33)]
        reject('source-count-budget', excess, required='Native Strict program requires 2-32 ordered C++ sources')
        print(f'S20_NATIVE_OWNERSHIP_SUMMARY_TRACE_PASS invocations={count} repeated_calls={repeat} audit={"passed" if args.strace else "not_requested"}', flush=True)


if __name__ == '__main__':
    main()
