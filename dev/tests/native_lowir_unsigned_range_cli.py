# SPDX-License-Identifier: Apache-2.0
"""Actual native O3 unsigned range facts with safe modular wrap control."""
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
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-unsigned-range'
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
        bounded=function_body(emitted,'bounded_range')
        wrapping=function_body(emitted,'wrapping_range')
        assert re.search(r'\badd nowrap u32\b[^\n]*\b3\b',bounded),bounded
        assert re.search(r'\badd u32\b[^\n]*\b4294967295\b',wrapping),wrapping
        assert not re.search(r'\b(?:add|sub) nowrap u32\b[^\n]*(?:4294967295|-1)\b',wrapping),wrapping
        assert re.search(r'\bstore\b[^\n]*\bvolatile\b',bounded),bounded
        assert re.search(r'\bstore\b[^\n]*\bvolatile\b',wrapping),wrapping
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native unsigned range: bounded nowrap, wrapping control and 146 output cells passed')


if __name__=='__main__':
    main()
