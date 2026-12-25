# SPDX-License-Identifier: Apache-2.0
"""Actual CPU source lowering/typed LowIR facts and native object."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    parser.add_argument('--expect-cpu-only', action='store_true',
                        help='Only for known CPU-only build; GPU request must fail explicitly')
    args = parser.parse_args()
    fixtures = Path(__file__).resolve().parent / 'fixtures/25a-shared-ir'
    common = [str(args.compiler.resolve()), '--backend=native', '--target=linux', '-std=c++23']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        obj, material = d/'probe.o', d/'facts.json'
        result = subprocess.run(common + ['--compile-device=cpu', '-O2', '-c',
                                          '--emit-compile-facts='+str(material),
                                          str(fixtures/'probe.cpp'), '-o', str(obj)],
                                text=True, capture_output=True, timeout=60)
        assert result.returncode == 0, result.stderr + result.stdout
        report = json.loads(material.read_text())
        assert report['factsSchema'] == 'cxc.lowir-facts.v1'
        assert report['requested'] == 'cpu' and report['loweringDevice'] == 'cpu'
        assert report['ok'] and report['optimizationChanged'] is False
        assert Path(report['input']).resolve() == (fixtures/'probe.cpp').resolve()
        functions = {f['name']: f for f in report['functions']}
        helper, entry = functions['shared_ir_helper'], functions['shared_ir_entry']
        assert helper['symbol'] != entry['symbol']
        for f in (helper, entry):
            assert f['location']['line'] > 0
            assert Path(f['location']['file']).resolve() == (fixtures/'probe.cpp').resolve()
            for stage in ('cfg', 'useDef'):
                row = f[stage]
                assert row['status'] == 'computed' and row['completed'] and row['attempted'], row
                assert row['device'] == 'cpu' and row['requested'] == 'cpu' and not row['fallback'], row
        edges = [edge for edge in report['callGraph']['edges']
                 if edge['caller'] == entry['symbol'] and edge['callee'] == helper['symbol']]
        assert len(edges) == 2 and not any(edge['recursive'] for edge in edges), edges
        constants = [r for r in report['directCallConstants']
                     if r['caller'] == entry['symbol'] and r['callee'] == helper['symbol'] and r['ordinal'] == 0]
        assert {r['instruction'] for r in constants} == {e['instruction'] for e in edges}, constants
        assert len(constants) == 2 and [r.get('value') for r in constants].count(9) == 1, constants
        assert sum('value' in r for r in constants) == 1, constants
        controls = functions['shared_ir_controls']['symbol']
        for name, expected in (('shared_ir_narrow', 255), ('shared_ir_wide', 0x8000000000000000),
                               ('shared_ir_wide_max', 0xffffffffffffffff),
                               ('shared_ir_pointer', None), ('shared_ir_float', None)):
            callee = functions[name]['symbol']
            cases = [r for r in report['directCallConstants']
                     if r['caller'] == controls and r['callee'] == callee and r['ordinal'] == 0]
            assert len(cases) == 1 and cases[0].get('value') == expected, (name, cases)
            if expected is None:
                assert cases[0]['state'] != 0 and 'value' not in cases[0], (name, cases)
            else:
                assert cases[0]['state'] == 0, (name, cases)

        # The same -1 value takes two genuinely different LowIR paths.
        # The cast emits an integer literal at the named signed boundary;
        # the source unary minus produces a temporary from unary neg.
        # Both must now give the same bit pattern, retaining the distinct
        # original direct-literal and temporary identities.
        signed = functions['shared_ir_negative']['symbol']
        cases = [r for r in report['directCallConstants']
                 if r['caller'] == controls and r['callee'] == signed and r['ordinal'] == 0]
        assert len(cases) == 2, cases
        direct = next(r for r in cases if r['temporary'] is None)
        unary = next(r for r in cases if r['temporary'] is not None)
        assert direct['state'] == 0 and direct['value'] == 0xffffffffffffffff, direct
        assert unary['state'] == 0 and unary['value'] == 0xffffffffffffffff, unary
        exe = d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()), '-std=c++23',
                        str(fixtures/'host.cpp'), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        invalid_obj = d/'invalid.o'
        invalid = subprocess.run(common + ['--compile-device=invalid', '-c',
                                            str(fixtures/'probe.cpp'), '-o', str(invalid_obj)],
                                 text=True, capture_output=True, timeout=30)
        assert invalid.returncode != 0 and 'cpu, gpu or auto' in invalid.stderr + invalid.stdout
        assert not invalid_obj.exists()
        if args.expect_cpu_only:
            failed_obj = d/'gpu.o'
            failure = subprocess.run(common + ['--compile-device=gpu', '-c',
                                                str(fixtures/'probe.cpp'), '-o', str(failed_obj)],
                                     text=True, capture_output=True, timeout=30)
            assert failure.returncode != 0 and 'GPU backend unavailable' in failure.stderr + failure.stdout
            assert not failed_obj.exists()
        print('actual CPU shared IR direct edges, constant/unknown and linked execution: PASS')


if __name__ == '__main__':
    main()
