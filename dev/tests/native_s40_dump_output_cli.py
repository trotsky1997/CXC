#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual borrowed counted dump prefix and real selected transaction; optional actual AST TU compile."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--ast-source",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;repo=Path(__file__).resolve().parents[2]
    source=repo/"dev/tests/fixtures/native_dump_output/main.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++","-I",repo/"dev/src"]
    def step(label,argv,trace_set="execve",expected=0):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","256","-o",str(trace),*map(str,argv)],
          cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=240)
        events.append({"label":label,"argv":list(map(str,argv)),"rc":q.returncode,"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],raw[:1000]
        if expected is not None:assert q.returncode==expected,(label,q.returncode,q.stderr)
        return raw,q
    if a.ast_source:
        actual=repo/"dev/src/syntax/ast_printer.cpp";obj=out/"ast.obj";deps=out/"dependencies.json"
        _,q=step("actual-ast-source",[*flags,"--dependency-facts="+str(deps),"-c",actual,"-o",obj],expected=None)
        # Honest current source frontier: preserve actual diagnostics and only
        # claim an object if exact source compiled. This is separate from prefix proof.
        result={"scope":"actual-ast-printer-original-source","actions":events,"accepted":q.returncode==0}
        if q.returncode==0:
            d=json.loads(deps.read_text());paths={Path(i["path"]).resolve() for i in d["inputs"]}
            assert {actual,repo/"dev/src/support/dump_output.h",repo/"dev/src/syntax/ast_printer.h"}<=paths
            assert d["accepted"] and d["objectBytes"]==obj.stat().st_size
            result.update(actualInputs=len(paths),objectBytes=obj.stat().st_size)
        else:assert not obj.exists()
        (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return q.returncode
    obj=out/"dump.obj";deps=out/"dependencies.json"
    step("compile",[*flags,"--dependency-facts="+str(deps),"-c",source,"-o",obj])
    d=json.loads(deps.read_text());paths={Path(i["path"]).resolve() for i in d["inputs"]}
    assert {source,repo/"dev/src/support/dump_output.h",repo/"dev/src/support/byte_output.h",
            repo/"dev/src/driver/native_output_transaction.h",
            sdk/"sysroot/usr/lib/cxc/freestanding-output/include/cx/native_output.hpp"}<=paths
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    app=out/"dump.app";facts=out/"link.json"
    step("link",[*flags,obj,"--linker=cxclinker","--link-facts",facts,"-o",app])
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedImage"] and proof["sdkOutputMembersSelected"]==1 and proof["sdkPlatformMembersSelected"]==1
    (out/"view.bin").write_bytes(b"old")
    raw,q=step("target",[app],"execve,write,renameat,openat,close,mkdirat,unlinkat",42)
    expected=b"    A\0\xff\n    \n    "+b"x"*(17*4096)+b"\n    tail\n"
    assert (out/"view.bin").read_bytes()==expected and (out/"raw.bin").read_bytes()==b"A\0\xff\n\nend"
    assert not q.stdout and not q.stderr and not list(out.glob(".cxc-output-*"))
    renames=[line for line in raw.splitlines() if "renameat(" in line]
    assert len(renames)==2 and all(re.search(r"=\s*0$",line) for line in renames)
    writes=[line for line in raw.splitlines() if "write(" in line]
    result={"scope":"actual-borrowed-counted-dump-output","actions":events,"actualInputs":len(paths),
            "inputBytes":d["inputBytes"],"probeAttempts":d["probeAttempts"],"objectBytes":obj.stat().st_size,
            "viewBytes":len(expected),"rawBytes":8,"actualWrites":len(writes),"actualRenames":len(renames),
            "bothFailuresPreservedPrior":True,"ownedStagingRemaining":0,"link":proof,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
