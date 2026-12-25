# SPDX-License-Identifier: Apache-2.0
"""Run the exact original PA32 local-lambda-std-function acceptance source."""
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
    p.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[2]/'pa32/tests/link/600-hosted-local-lambda-std-function-link-smoke.t.1')
    p.add_argument('--inspect-tool',type=Path,default=Path(__file__).resolve().parents[2]/'scripts/check_object_expectations.pl')
    args=p.parse_args()
    if not (args.cxx_include/'functional').is_file() or not (args.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <functional> and target c++config.h required')
    if not (args.sdk_lib/'libstdc++.so').is_file():
        p.error('actual packaged SDK libstdc++.so required')
    if not args.fixture.is_file():
        p.error('original PA32 local-lambda-std-function source required')
    profile=[str(args.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-D_POSIX_C_SOURCE=200809L','-I'+str(args.cxx_include.resolve()),
             '-I'+str(args.target_include.resolve()),*('-I'+str(x.resolve()) for x in args.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        source=d/'original.cpp'
        # Preserve original file byte-for-byte. The .cpp suffix selects C++ mode.
        source.write_bytes(args.fixture.read_bytes())
        obj=d/'original.o'
        r=subprocess.run(profile+['-c',str(source),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        spec=args.fixture.with_suffix('').with_suffix('.inspect.expect')
        inspection=subprocess.run(['perl',str(args.inspect_tool.resolve()),str(spec.resolve()),str(obj)],capture_output=True,text=True,timeout=60)
        assert (inspection.returncode,inspection.stdout)==(0,args.fixture.with_suffix('').with_suffix('.ref.inspect').read_text()),(inspection.stdout,inspection.stderr)
        print(inspection.stdout,end='')
        exe=d/'original'
        subprocess.run([str(args.elf_host_linker.resolve()),str(obj),'-L'+str(args.sdk_lib.resolve()),
                        '-Wl,-rpath,'+str(args.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        assert (r.returncode,r.stdout)==(0,'12\n'),(r.returncode,r.stdout,r.stderr)
        print('NATIVE_SDK_LOCAL_LAMBDA_STD_FUNCTION_ORIGINAL_PASS')
if __name__=='__main__':
    main()
