# SPDX-License-Identifier: Apache-2.0
"""Native range and mask test merging including wraparound controls."""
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
    parser.add_argument('--runtime-only',action='store_true',help='Only execute native runtime fixtures; does not accept the optimization gate')
    args=parser.parse_args()
    fixtures=Path(__file__).resolve().parent/'fixtures/14a-test-merging'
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
            for name in ('signed_range','wrap_range','merged_mask','overlapping_mask','inequality_union'):
                body=function_body(emitted,name)
                assert len(re.findall(r'\bcmp\b',body))==1,body
                assert not re.search(r'\bbranch\b',body),body
            for name,combined in [('merged_mask','255'),('overlapping_mask','63'),('inequality_union','255')]:
                body=function_body(emitted,name)
                assert re.search(r'\band\b[^\n]*\b'+combined+r'\b',body),body
        exe=d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native test merging: 86 runtime values passed'+(' (optimization gate NOT tested)' if args.runtime_only else '; five single-compare bodies passed'))


if __name__=='__main__':
    main()
