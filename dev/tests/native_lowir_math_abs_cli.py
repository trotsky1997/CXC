# SPDX-License-Identifier: Apache-2.0
"""Native absolute-value lowering with signed integer and IEEE bits."""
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
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-math-abs'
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
        for name,mask in [('abs64_value','9223372036854775807'),('abs32_value','2147483647')]:
            body=function_body(emitted,name)
            assert re.search(r'\band\b[^\n]*\b'+mask+r'\b',body),body
            assert not re.search(r'\bcall\b',body),body
        for name in ('abs32_integer','abs64_integer'):
            body=function_body(emitted,name)
            assert not re.search(r'\bcall\b',body),body
            assert re.search(r'\b(?:neg|sub|select|xor)\b',body),body
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-lm','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native absolute values: four lowered functions and 26 value/bit cases passed')


if __name__=='__main__':
    main()
