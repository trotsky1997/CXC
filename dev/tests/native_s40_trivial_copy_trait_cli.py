#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual typed copyability predicate, scoped selected source and real owner refusals."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    p.add_argument("--installed",action="store_true")
    p.add_argument("--destructible",action="store_true",help="Distinct actual destructor predicate fixture")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];fixture=Path(__file__).resolve().parent/("fixtures/native_trivial_destructor_trait" if a.destructible else "fixtures/native_trivial_copy_trait")
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include"
    source={"type_traits":repo/"sdk/native-minimal/freestanding-headers/include/type_traits",
            "cx/type_traits_core.hpp":repo/"sdk/runtime/include/cx/type_traits_core.hpp"}
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    if a.installed:
        expected={selected/x for x in source}
    else:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        for path,original in source.items():(overlay/path).symlink_to(original)
        expected=set(source.values());flags+=["-I",overlay]
    def run(label,args,success,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
             cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180,umask=0o077)
        events.append({"label":label,"rc":q.returncode,"argv":list(map(str,args)),"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        actual=trace.read_text();assert re.findall(r'execve\("([^"]+)"',actual)==[str(args[0])]
        assert q.returncode==success,(label,q.returncode,q.stderr)
        return actual
    obj=out/"positive.obj";dep=out/"dependencies.json";diag=out/"positive.diagnostic.json"
    run("positive",[*flags,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",fixture/"main.cpp","-o",obj],0)
    d=json.loads(dep.read_text());paths={Path(i["path"]).resolve() for i in d["inputs"]}
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert {x.resolve() for x in expected}<=paths
    if a.installed:
        # The new matching installed positive consumes the genuine moved
        # char traits exactly once at the shared root, plus actual owning
        # string/decimal/memory source dependencies (no source overlay).
        assert all(x==fixture/"main.cpp" or x.is_relative_to(sdk) for x in paths),paths
        assert {selected/"cx/native_char_traits.hpp",selected/"cx/char_traits_core.hpp",
                sdk/"sysroot/usr/lib/cxc/freestanding-string/include/cx/native_decimal_tail.hpp",
                sdk/"sysroot/usr/lib/cxc/freestanding-memory/include/memory"}<=paths
    app=out/"positive.app";link=out/"link.json"
    run("link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",app],0)
    proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedImage"]
    if a.installed:
        assert proof["sdkMemoryMembersDecoded"]==1 and proof["sdkMemoryMembersSelected"]==1
        assert proof["sdkStdexceptMembersDecoded"]==1 and proof["sdkStdexceptMembersSelected"]==1
        assert Path(proof["sdkMemoryArchive"])==sdk/"sysroot/usr/lib/cxc/freestanding-memory/libcxrt-memory.a"
        assert Path(proof["sdkStdexceptArchive"])==sdk/"sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a"
    run("target",[app],42,"execve,mmap,munmap,brk")
    prior=obj.read_bytes()
    # Current installed positive-only route proves real newly selected
    # header dependencies without repeating the already rejected direct cases.
    if not a.installed:
        for name in ("owner_negative","incomplete_negative"):
            bad=out/(name+".obj");bad_diag=out/(name+".diagnostic.json")
            run(name,[*flags,"--diagnostic-facts="+str(bad_diag),"-c",fixture/(name+".cpp"),"-o",bad],1)
            assert not bad.exists() and obj.read_bytes()==prior
            report=json.loads(bad_diag.read_text());assert not report["accepted"] and report["diagnostics"],report
    result={"scope":("actual-scoped-native-trivially-destructible" if a.destructible else "actual-scoped-native-trivially-copyable"),"installed":a.installed,"actions":events,
          "objectBytes":obj.stat().st_size,"actualInputs":len(paths),"link":proof,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
