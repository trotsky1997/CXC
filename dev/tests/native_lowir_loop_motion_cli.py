# SPDX-License-Identifier: Apache-2.0
"""Native loop invariant product and zero-trip speculation boundaries."""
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
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-loop-motion'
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
        body=function_body(emitted,'invariant_product')
        multiply=re.findall(r'\bmul\b[^\n]*\bu32\b',body)
        assert len(multiply)==1,body
        assert re.search(r'\bmul\b[^\n]*\bu32\b.*\bphi\b',body,re.S),body
        for block in re.split(r'(?m)^\s*block \^',body):
            if re.search(r'\bphi\b',block):
                assert not re.search(r'\bmul\b',block),block
        assert re.search(r'\bstore\b[^\n]*\bvolatile\b',body),body
        div=function_body(emitted,'guarded_loop_div')
        assert re.search(r'\b(?:udiv|div)\b',div),div
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native loop motion: invariant multiply placement and seven runtime buffers passed')


if __name__=='__main__':
    main()
