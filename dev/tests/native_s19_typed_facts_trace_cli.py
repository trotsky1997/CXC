# SPDX-License-Identifier: Apache-2.0
"""Real Native typed-fact and diagnostic workload; no host frontend fallback."""
import argparse
import json
import os
import re
import subprocess
import tempfile
import time
from pathlib import Path


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--sdk-root', required=True, type=Path)
    p.add_argument('--strace', type=Path)
    p.add_argument('--audit-log', type=Path)
    p.add_argument('--without-process-audit', action='store_true')
    args = p.parse_args()
    assert args.without_process_audit != bool(args.strace), 'select exactly one audit mode'
    assert not args.strace or args.audit_log, '--strace requires --audit-log'
    sdk = args.sdk_root.resolve(strict=True)
    compiler = (sdk / 'bin/cxc').resolve(strict=True)
    sysroot = (sdk / 'sysroot').resolve(strict=True)
    count = 0
    with tempfile.TemporaryDirectory(prefix='native-s19-facts-') as temp:
        d = Path(temp)
        profile = [str(compiler), '--backend=native', '--compile-device=cpu',
                   '--target=linux', '-std=c++23', f'--sysroot={sysroot}']
        if args.audit_log:
            args.audit_log.write_text('')

        def run(name, flags, *, expected=0, target=False):
            nonlocal count
            raw = list(map(str, flags)) if target else [*profile, *map(str, flags)]
            trace = d / f'{count}.strace'
            call = ([str(args.strace), '-f', '-e', 'trace=execve', '-s', '4096',
                     '-o', str(trace), *raw] if args.strace else raw)
            tick = time.monotonic_ns()
            result = subprocess.run(call, cwd=d, capture_output=True, timeout=90)
            elapsed = time.monotonic_ns() - tick
            count += 1
            print(f'{name}: rc={result.returncode} elapsed_ns={elapsed} stdout_bytes={len(result.stdout)} stderr_bytes={len(result.stderr)}', flush=True)
            if '--stats' in raw:
                print(result.stderr.decode(errors='replace'), end='', flush=True)
            if args.strace:
                with args.audit_log.open('a') as audit:
                    audit.write(f'=== {name} ===\n' + trace.read_text())
                lines = [line for line in trace.read_text().splitlines() if 'execve(' in line and '= 0' in line]
                assert len(lines) == 1 and f'"{raw[0]}"' in lines[0], lines
            assert result.returncode == expected, (raw, result.returncode, result.stderr.decode(errors='replace')[:4000], result.stdout[:2000])
            return result

        def facts(path):
            return json.loads(path.read_bytes())

        def stats(result):
            stream = (result.stdout + result.stderr).decode(errors='replace')
            lines = [line for line in stream.splitlines() if 'cppgm typed facts stats' in line]
            assert len(lines) == 1, stream[-6000:]
            fields = {key: int(value) for key, value in re.findall(r'(\w+)=(\d+)', lines[0])}
            print(lines[0], flush=True)
            return fields

        module = 'facts.trace'
        provider = d / 'provider.cppm'
        provider.write_text('export module facts.trace;\nexport extern "C" int imported_value(int v) noexcept { return v; }\n')
        bmi, provider_obj, provider_report = (d / n for n in ('provider.bmi', 'provider.o', 'provider.json'))
        run('provider', ['--strict', f'--module-provider={module}', f'--module-bmi={bmi}',
                         f'--module-facts={provider_report}', '-c', provider, '-o', provider_obj])
        assert bmi.read_bytes().startswith(b'CXCBMI17') and provider_obj.read_bytes()[:4] == b'\x7fELF'
        pieces = ['import facts.trace;', 'int main() {', '  bool flag = true;']
        repeat = 256
        pieces += [f'  int local_{i:03d} = imported_value(flag);' for i in range(repeat)]
        pieces += ['  return local_000 + 41;', '}']
        source = d / 'consumer.cpp'
        source.write_text('\n'.join(pieces) + '\n')
        obj, typed, diag, import_report = (d / n for n in ('consumer.o', 'typed.json', 'diagnostic.json', 'import.json'))
        flags = [f'--module-import={module}={bmi}', '--stats', '-c', source]
        enabled = run('typed-with-diagnostics', [*flags, '-o', obj, f'--module-import-facts={import_report}', f'--typed-facts={typed}', f'--diagnostic-facts={diag}'])
        enabled_stats = stats(enabled)
        report = facts(typed)
        imported_proof = facts(import_report)
        assert imported_proof['accepted'] is True and imported_proof['importedCalls'] == repeat
        assert report['schema'] == 'cxc.native-typed-facts.v1' and report['scope'] == 'native-typed-facts-v1', report.keys()
        assert report['frontend'] == 'CXCfronted' and report['accepted'] is True and report['target'] == 'linux-x64'
        assert report['safety'] == 'ordinary-native' and report['columnUnit'] == 'byte'
        assert Path(report['source']).resolve() == source
        assert report['imports'] == [{'name': module, 'bmi': str(bmi)}], report['imports']
        assert report['dependencies'] == [], report['dependencies']
        types = {row['id']: row for row in report['types']}
        entities = {row['id']: row for row in report['entities']}
        assert len(types) == len(report['types']) and len(entities) == len(report['entities'])
        named = {}
        for row in entities.values():
            named.setdefault(row['name'], []).append(row)
            if row['typeId'] is not None:
                assert row['typeId'] in types, row
        names = [f'local_{i:03d}' for i in range(repeat)]
        locals_ = [named[n][0] for n in names]
        assert all(len(named[n]) == 1 for n in names)
        local_type = locals_[0]['typeId']
        assert local_type in types and all(row['typeId'] == local_type for row in locals_)
        imported, = named['imported_value']
        flag, = named['flag']
        assert imported['imported'] is True and imported['module'] == module
        assert imported['defined'] is False and imported['instantiated'] is False, imported
        assert flag['typeId'] != local_type and flag['typeId'] in types
        assert types[local_type]['fundamental'] == 'int' and types[flag['typeId']]['fundamental'] == 'bool'
        signature = types[imported['typeId']]
        assert signature['elementTypeId'] == local_type and signature['parameterTypeIds'] == [local_type], signature
        for row in types.values():
            if row['elementTypeId'] is not None:
                assert row['elementTypeId'] in types, row
            assert all(i in types for i in row['parameterTypeIds']), row
        declarations = {row['entityId']: row for row in report['declarations'] if row['entityId'] is not None}
        for i, row in enumerate(locals_):
            declared = declarations[row['id']]
            assert declared['line'] == i + 4 and Path(declared['file']).resolve() == source, declared
            assert declared['typeId'] == local_type and declared['column'] > 0, declared
        calls = []
        conversions = []
        for row in report['expressions']:
            if row['typeId'] is not None:
                assert row['typeId'] in types, row
            if row['entityId'] is not None:
                assert row['entityId'] in entities, row
            if row['directCall'] and row['entityId'] == imported['id']:
                calls.append(row)
            conv = row['conversion']
            if conv is not None:
                assert conv['targetTypeId'] in types and conv['resultTypeId'] in types, row
                if row['entityId'] == flag['id'] and conv['targetTypeId'] == local_type:
                    conversions.append(row)
        assert {row['line'] for row in calls} == set(range(4, 4 + repeat)) and len(calls) == repeat, (len(calls), calls[:2])
        assert {row['line'] for row in conversions} == set(range(4, 4 + repeat)) and len(conversions) == repeat, (len(conversions), conversions[:2])
        work = report['work']
        assert work['typeRows'] == len(types) and work['entityRows'] == len(entities)
        assert work['declarations'] == len(report['declarations']) and work['expressions'] == len(report['expressions'])
        assert work['typeRequests'] >= work['typeRows'] and work['entityRequests'] >= work['entityRows']
        assert work['directCalls'] >= repeat and work['conversions'] >= repeat and work['importedEntities'] >= 1
        assert work['walkNodes'] >= work['expressions'] and work['walkNodes'] <= 32 * repeat, work
        assert work['templateInstances'] == 0 and work['dependencies'] == len(report['dependencies']), work
        assert report['lowering']['functions'] >= 1 and report['lowering']['instructions'] >= repeat
        assert enabled_stats['requested'] == 1 and enabled_stats['walk_nodes'] == work['walkNodes']
        assert enabled_stats['type_requests'] == work['typeRequests']
        good_diag = facts(diag)
        assert good_diag['schema'] == 'cxc.native-diagnostic-facts.v1' and good_diag['scope'] == 'native-production-diagnostics-v1'
        assert good_diag['accepted'] is True and good_diag['complete'] is True and good_diag['diagnosticCount'] == 0 and good_diag['diagnostics'] == []
        print('typed_work=' + json.dumps(work, sort_keys=True), flush=True)
        print('typed_lowering=' + json.dumps(report['lowering'], sort_keys=True), flush=True)
        print(f'typed_report_bytes={typed.stat().st_size} diagnostic_report_bytes={diag.stat().st_size} obj_bytes={obj.stat().st_size}', flush=True)

        # The normal non-module frontend records an actual installed header dependency.
        header_src = d / 'headers.cpp'
        header_src.write_text('#include <stdint.h>\nint result() { uint32_t n = 42u; return static_cast<int>(n); }\n')
        header_obj, header_report = d / 'headers.o', d / 'headers.json'
        run('installed-header-dependencies', ['-c', header_src, '-o', header_obj, f'--typed-facts={header_report}'])
        header_facts = facts(header_report)
        assert Path(header_facts['source']).resolve() == header_src
        assert str(sysroot / 'usr/include/stdint.h') in header_facts['dependencies'], header_facts['dependencies']
        assert header_facts['imports'] == [] and header_facts['work']['importedEntities'] == 0
        assert header_facts['work']['dependencies'] == len(header_facts['dependencies'])
        assert header_obj.read_bytes()[:4] == b'\x7fELF'
        print('actual_header_dependencies=' + json.dumps(header_facts['dependencies']), flush=True)

        # The ordinary opt-out is an observable contract, not a speed baseline:
        # no fact tree walk or type/entity query occurs without the requested report.
        plain = d / 'plain.o'
        disabled = run('without-typed-facts', [*flags, '-o', plain, f'--module-import-facts={d / "plain-import.json"}'])
        off = stats(disabled)
        assert off['requested'] == 0
        assert all(value == 0 for key, value in off.items() if key != 'requested'), off
        assert obj.read_bytes()[:4] == plain.read_bytes()[:4] == b'\x7fELF'
        exe = d / 'program'
        run('native-internal-link', ['--linker=cxclinker', obj, provider_obj, '-o', exe])
        run('execute-valid-native', [exe], expected=42, target=True)

        # The compiler must not replace prior success artifacts with a failed
        # translation. Only the actual diagnostic report is updated on failure.
        prior_obj, prior_typed, prior_import = obj.read_bytes(), typed.read_bytes(), import_report.read_bytes()
        for label, text, token in [
                ('missing-name', 'import facts.trace;\nint main() { return missing_fact; }\n', 'missing_fact'),
                ('missing-call', 'import facts.trace;\nint main() { return missing_function(1); }\n', 'missing_function')]:
            bad = d / f'{label}.cpp'
            bad.write_text(text)
            failure = run(label, [f'--module-import={module}={bmi}', f'--module-import-facts={import_report}', '-c', bad, '-o', obj,
                                  f'--typed-facts={typed}', f'--diagnostic-facts={diag}'], expected=1)
            assert obj.read_bytes() == prior_obj and typed.read_bytes() == prior_typed and import_report.read_bytes() == prior_import
            diagnostic = facts(diag)
            assert diagnostic['accepted'] is False and diagnostic['complete'] is True and diagnostic['diagnosticCount'] == len(diagnostic['diagnostics']) >= 1, diagnostic
            print('actual_reject=' + json.dumps(diagnostic, sort_keys=True), flush=True)
            location = diagnostic['diagnostics'][0]['location']
            assert Path(location['file']).resolve() == bad and location['line'] == 2
            assert location['column'] == text.splitlines()[1].index(token) + 1
            record = diagnostic['diagnostics'][0]
            assert record['severity'] == 'error' and record['stage'] == 'semantic' and record['code'] is None
            assert record['message'] and location['columnUnit'] == 'byte' and location['system'] is False
            if record['range'] is not None:
                span = record['range']
                assert span['source'] == 'written-token' and span['endInclusive'] is True
                assert span['start'] == location, span
                end = span['end']
                assert end['file'] == location['file'] and end['line'] == location['line']
                assert end['column'] == location['column'] + len(token) - 1, span
        # Bounded actual report identity storage: no malicious object or
        # generated code is executed. 4097 distinct ordinary source bindings
        # cannot silently produce an incomplete accepted typed report.
        limit_src = d / 'identity-limit.cpp'
        limit_src.write_text('int main() {\n' + ''.join(f'  int bound_{i:04d} = {i};\n' for i in range(4097)) + '  return 42;\n}\n')
        limit = run('typed-identity-budget', ['--stats', '-c', limit_src, '-o', obj,
                                              f'--typed-facts={typed}', f'--diagnostic-facts={diag}'], expected=1)
        message = 'native typed facts entity identity budget exceeded'
        assert message.encode() in limit.stderr, limit.stderr.decode(errors='replace')[-4000:]
        assert obj.read_bytes() == prior_obj and typed.read_bytes() == prior_typed
        budget_diag = facts(diag)
        assert budget_diag['accepted'] is False and budget_diag['complete'] is True and budget_diag['diagnosticCount'] == 1, budget_diag
        budget_record, = budget_diag['diagnostics']
        assert budget_record['message'] == message and budget_record['stage'] == 'semantic' and budget_record['severity'] == 'error'
        assert budget_record['code'] is None and budget_record['location'] is None and budget_record['range'] is None
        assert budget_diag['locationQueries'] == budget_diag['rangeQueries'] == 0, budget_diag
        print('actual_identity_budget_reject=' + json.dumps(budget_diag, sort_keys=True), flush=True)
        print(f'S19_NATIVE_TYPED_FACTS_TRACE_PASS invocations={count} conversions={repeat} direct_calls={repeat} audit={"passed" if args.strace else "not_requested"}', flush=True)


if __name__ == '__main__':
    main()
