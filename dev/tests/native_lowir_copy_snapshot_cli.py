# SPDX-License-Identifier: Apache-2.0
"""Native copy coalescing and snapshot preservation across source mutations."""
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
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-copy-snapshot'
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
        direct=function_body(emitted,'copy_through_local')
        copies=re.findall(r'\bcopyobj\b',direct)
        if copies:
            assert len(copies)==1,direct
        else:
            # Direct scalarization also removes the local snapshot slot.
            loads=list(re.finditer(r'\bload i64\b',direct))
            stores=list(re.finditer(r'\bstore i64\b',direct))
            assert len(loads)==4 and len(stores)==4,direct
            assert loads[-1].start()<stores[0].start(),direct
        assert not re.search(r'\b(?:slot|stackalloc)\b',direct),direct
        call=function_body(emitted,'copy_after_call')
        assert re.search(r'\bcall\b[^\n]*@mutate_quad',call),call
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-o',str(exe)], check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native copy coalescing: direct path and six runtime snapshot cases passed')


if __name__=='__main__':
    main()
