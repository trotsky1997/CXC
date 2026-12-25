# SPDX-License-Identifier: Apache-2.0
"""Native memory forwarding versus aliasing, call and volatile boundaries."""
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
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-memory-forward'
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
        for name,stores in [('direct_forward',1),('distinct_field_forward',2)]:
            body=function_body(emitted,name)
            assert not re.search(r'\bload\b',body),body
            assert len(re.findall(r'\bstore\b',body))==stores,body
        alias=function_body(emitted,'may_alias')
        assert re.search(r'\bload\b',alias),alias
        changing=function_body(emitted,'call_changes')
        assert re.search(r'\bcall\b[^\n]*@mutate.*\bload\b',changing,re.S),changing
        volatile=function_body(emitted,'volatile_control')
        assert re.search(r'\bstore\b[^\n]*\bvolatile\b',volatile),volatile
        assert re.search(r'\bload\b[^\n]*\bvolatile\b',volatile),volatile
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native memory forwarding: five LowIR boundaries and seven runtime cases passed')


if __name__=='__main__':
    main()
