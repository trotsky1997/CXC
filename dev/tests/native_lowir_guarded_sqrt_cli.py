# SPDX-License-Identifier: Apache-2.0
"""Native guarded square root with Linux libm domain-error fallback."""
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
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-guarded-sqrt'
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu',
             '--target=linux','-std=c++23','-O2']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        lowir,obj=d/'probe.lowir',d/'probe.o'
        for output,option in ((lowir,[profile[0], "emit", "lowir", *profile[1:]]),(obj,[*profile, "-c"])):
            result=subprocess.run([*option, str(fixtures/'probe.cpp'), '-o', str(output)],
                                  text=True,capture_output=True,timeout=60)
            assert result.returncode==0,result.stderr+result.stdout
        emitted=lowir.read_text()
        for name,suffix in [('guarded_root',''),('guarded_root32','f')]:
            body=function_body(emitted,name)
            assert re.search(r'\bunary sqrt\b',body),body
            assert re.search(r'\bcall\b[^\n]*@sqrt'+suffix+r'\b',body),body
            assert re.search(r'\bbranch\b',body),body
        known=function_body(emitted,'known_root')
        assert re.search(r'\bunary sqrt\b',known),known
        assert not re.search(r'\bcall\b[^\n]*@sqrt\b',known),known
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-lm','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native guarded sqrt: two fallback bodies, known-root fast path and 19 value/errno cases passed')


if __name__=='__main__':
    main()
