# SPDX-License-Identifier: Apache-2.0
"""Actual source unary negation observations through CPU shared LowIR."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu',
               '--target=linux', '-std=c++23']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        src = d/'neg.cpp'
        src.write_text("""
extern "C" unsigned accept32(unsigned x) {return x;}
extern "C" long accept64(long x) {return x;}
extern "C" unsigned neg32() {return accept32(-1U);}
extern "C" unsigned neg32_high() {return accept32(-0x80000000U);}
extern "C" long neg64() {return accept64(-1L);}
extern "C" unsigned neg_unknown(unsigned x) {return accept32(-x);}
""", encoding='ascii')
        obj, material = d/'neg.o', d/'facts.json'
        result = subprocess.run(profile + ['-O2', '-c', str(src), '-o', str(obj),
                                            '--emit-compile-facts='+str(material)], text=True,
                                capture_output=True, timeout=60)
        assert result.returncode == 0, result.stderr + result.stdout
        report = json.loads(material.read_text())
        assert report['factsSchema'] == 'cxc.lowir-facts.v1' and report['ok']
        assert report['requested'] == 'cpu' and report['loweringDevice'] == 'cpu'
        functions = {f['name']: f['symbol'] for f in report['functions']}
        for caller, callee, expected in (('neg32','accept32',0xffffffff),
                                         ('neg32_high','accept32',0x80000000),
                                         ('neg64','accept64',0xffffffffffffffff),
                                         ('neg_unknown','accept32',None)):
            cases = [r for r in report['directCallConstants']
                     if r['caller']==functions[caller] and r['callee']==functions[callee] and r['ordinal']==0]
            assert len(cases) == 1 and cases[0]['temporary'] is not None, cases
            r = cases[0]
            if expected is None:
                assert r['state'] != 0 and 'value' not in r, r
            else:
                assert r['state'] == 0 and r['value'] == expected, r
        host = d/'host.cpp'
        host.write_text('extern "C" unsigned neg32(), neg32_high(), neg_unknown(unsigned);\n'
                        'extern "C" long neg64();\n'
                        'int main(){ return neg32()==0xffffffffU && neg32_high()==0x80000000U && '
                        'neg64()==-1L && neg_unknown(7)==0xfffffff9U && neg_unknown(0)==0 ? 0 : 1; }\n',
                        encoding='ascii')
        exe = d/'neg'
        subprocess.run([str(args.elf_host_linker.resolve()), str(host), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)


if __name__ == '__main__':
    main()
