#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One actual diagnostic-only probe of candidate vendor vector<bool> shape."""
import argparse,json,os,re,shutil,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser()
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    fixture=repo/"dev/tests/fixtures/native_vector_bool_diagnostic/main.cpp"
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-vector/include/cx/native_vector.hpp"
    assert selected.is_file()
    lines=selected.read_text().splitlines()
    expected=[n for n,l in enumerate(lines,1) if 'static_assert(cx::rt::finite_vector_detail::supported<T>::value' in l]
    assert len(expected)==1
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"vector-bool.obj";diag=out/"diagnostics.json"
    argv=[driver,"--backend=native","--compile-device=cpu","--target=linux","-std=c++29",
          "-nostdinc","-nostdinc++","--sysroot="+str(sdk/"sysroot"),"-O0","-fdiagnostics-color=never",
          "-ffreestanding","--sdk-component=freestanding-runtime","--diagnostic-facts="+str(diag),
          "-c",fixture,"-o",obj]
    trace=out/"compile.trace";tracer=Path(shutil.which(a.strace) or a.strace).resolve(strict=True)
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","DEPENDENCIES_OUTPUT","LD_LIBRARY_PATH"):
        env.pop(key,None)
    t=time.monotonic_ns()
    result=subprocess.run([str(tracer),"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*map(str,argv)],
        cwd=out,env=env,capture_output=True,timeout=120)
    elapsed=time.monotonic_ns()-t
    (out/"compile.stdout").write_bytes(result.stdout);(out/"compile.stderr").write_bytes(result.stderr)
    raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
    d=json.loads(diag.read_text()) if diag.exists() else {}
    rows=d.get("diagnostics",[])
    exact=[x for x in rows if x.get("stage")=="semantic" and x.get("message")=="static assertion failed" and
           Path(x["location"]["file"]).resolve()==selected.resolve() and x["location"]["line"]==expected[0]]
    reproduced=result.returncode==1 and not obj.exists() and d.get("accepted") is False and d.get("complete") is True and len(exact)==1
    observation={"scope":"actual-vector-bool-template-member-diagnostic-only","argv":list(map(str,argv)),
         "rc":result.returncode,"elapsedNs":elapsed,"executed":executed,"objectExists":obj.exists(),
         "objectBytes":obj.stat().st_size if obj.exists() else 0,"compilerInvocations":1,"links":0,"targets":0,
         "selectedSupportedElementLine":expected[0],"sameSelectedAssertionReproduced":reproduced,
         "originalInstantiationIdentityEstablished":False,"diagnostics":d}
    (out/"observation.json").write_text(json.dumps(observation,indent=2)+"\n")
    assert executed==[str(driver)] and "execveat(" not in raw and "connect(" not in raw
    print(json.dumps(observation))
    assert reproduced,observation
if __name__=="__main__":main()
