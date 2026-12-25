# SPDX-License-Identifier: Apache-2.0
"""Native arithmetic shift sign-copy facts before truncation/extension."""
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
    parser.add_argument('--runtime-only',action='store_true',help='Value semantics only, not optimizer acceptance')
    args=parser.parse_args()
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-shift-sign'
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
        if not args.runtime_only:
            for name in ('shifted_sign64','shifted_sign32','shifted_sign_deep'):
                body=function_body(emitted,name)
                assert re.search(r'\bshr\b',body),body
                assert not re.search(r'\b(?:trunc|sext)\b',body),body
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native shift sign copies: 31 runtime values passed'+(' (optimization gate NOT tested)' if args.runtime_only else '; three reduced shift bodies passed'))


if __name__=='__main__':
    main()
