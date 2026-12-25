# SPDX-License-Identifier: Apache-2.0
"""Native small bit recurrence table lowering with inversion and length controls."""
import argparse
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


def function_body(text,name):
    match=re.search(r'(?ms)^function @'+re.escape(name)+r'\([^\n]*\{\n(.*?)^}',text)
    assert match,name
    return match.group(1)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',required=True,type=Path)
    parser.add_argument('--elf-host-linker',required=True,type=Path)
    args=parser.parse_args()
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-bit-recurrence'
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu',
             '--target=linux','-std=c++23','-O3']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        lowir,obj=d/'probe.lowir',d/'probe.o'
        for output,option in ((lowir,[profile[0], "emit", "lowir", *profile[1:]]),(obj,[*profile, "-c"])):
            result=subprocess.run([*option, str(fixtures/'probe.cpp'), '-o', str(output)],
                                  text=True,capture_output=True,timeout=60)
            assert result.returncode==0,result.stderr+result.stdout
        emitted=lowir.read_text()
        refs=[]
        for name in ('recur4','recur_inverted4'):
            body=function_body(emitted,name)
            ref=re.search(r'@__bit_table_\d+',body)
            assert ref,body
            refs.append(ref.group())
            assert re.search(r'\bload\b',body),body
        assert len(set(refs))==2,refs
        shorter=function_body(emitted,'recur_short')
        assert not re.search(r'@__bit_table_\d+',shorter),shorter
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native bit recurrence: two separate bounded tables and 48 runtime values passed')


if __name__=='__main__':
    main()
