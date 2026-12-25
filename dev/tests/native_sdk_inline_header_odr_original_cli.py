# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 inline-header-odr acceptance source."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    p.add_argument('--sdk-lib',required=True,type=Path)
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/700-hosted-inline-header-odr-link-smoke.t.1')
    args=p.parse_args()
    if not (args.cxx_include/'memory').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <memory> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 inline-header-odr source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        # The original paired TUs and shared header are copied byte-for-byte.
        sources=[args.fixture, args.fixture.with_suffix('.2')]
        header=args.fixture.with_suffix('').with_suffix('.shared.h')
        (d/header.name).write_bytes(header.read_bytes())
        objs=[]
        for index, original in enumerate(sources):
            source=d/f'original-{index}.cpp'
            source.write_bytes(original.read_bytes())
            obj=d/f'original-{index}.o'
            r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
            assert r.returncode==0,(original,r.stderr)
            objs.append(str(obj))
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),*objs,'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,''),(r.returncode,r.stdout,r.stderr)
        # Supplement the original link-only main with actual calls in a second executable.
        # Preserve original sources, rename only main on this second compilation.
        calls=d/'calls.cpp'
        calls.write_text('bool main_probe(); bool other_probe();\nint main() { if (!main_probe()) return 1; if (!other_probe()) return 2; return 0; }\n')
        renamed=d/'renamed.o'
        probe=d/'calls.o'
        for flags, input_path, output_path in [
            (['-Dmain=original_link_smoke_main'],d/'original-0.cpp',renamed),
            ([],calls,probe),
        ]:
            r=subprocess.run(profile+flags+['-c',str(input_path),'-o',str(output_path)],capture_output=True,text=True,timeout=120)
            assert r.returncode==0,r.stderr
        calls_exe=d/'calls'
        subprocess.run([str(args.elf_host_linker.resolve()),str(renamed),objs[1],str(probe),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(calls_exe)],check=True,timeout=60)
        r=subprocess.run([str(calls_exe)],capture_output=True,text=True,timeout=30)
        assert r.returncode==0,(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_INLINE_HEADER_ODR_ORIGINAL_PASS')
if __name__=='__main__':
    main()
