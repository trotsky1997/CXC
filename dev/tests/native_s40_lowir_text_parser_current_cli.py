#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One actual unchanged current CP144 Native text Parser owner."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();repo=Path(__file__).resolve().parents[2]
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    assert driver==(repo.parent/"installed-g1-cp144-grouped-final-admission-runtime/bin/cxc").resolve(strict=True)
    src=repo/"dev/src/lowir/text_parser.cpp"
    assert src.stat().st_size==43895
    inventory=Path("/evidence/S40/receipts/cxc-full-selected-g1-cp31-void-pack-role-filesystem/receipt.json")
    def find(x):
        if isinstance(x,list):
            return [r for v in x for r in find(v)]
        if isinstance(x,dict):
            if x.get("relative")=="dev/src/lowir/text_parser.cpp":return [x]
            return [r for v in x.values() for r in find(v)]
        return []
    rows=find(json.loads(inventory.read_text()))
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["sourceBytes"]==43895 and rows[0]["source"]==str(src)
    prior=repo.parent/"work/cp165-text-reader-causal-current-provider/receipts"
    demands={"_ZN5lowir4text6Parser5parseEPKcS3_RKSs",
             "_ZN5lowir4text6Parser6finishEv",
             "_ZN5lowir4text6ParserC1ERNS_7ProgramE"}
    previous=json.loads((prior/"observation.json").read_text())
    prior_obj=prior/"production.obj";st=prior_obj.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(35,7100133,72832)
    dep=prior/"production.dependencies.json";ds=dep.stat()
    assert (ds.st_dev,ds.st_ino,ds.st_size)==(35,7100134,106497)
    assert previous["status"]=="production-compiled" and previous["rc"]==0 and previous["argv"][0]==str(driver)
    assert previous["currentSourceBytes"]==2442 and previous["objectBytes"]==72832
    named=subprocess.check_output(["nm","-u",str(prior_obj)],text=True)
    assert {v.split()[-1] for v in named.splitlines() if "_ZN5lowir4text6Parser" in v}==demands
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json"
    trace=out/"production.trace"
    argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-nostdinc","-nostdinc++","-O0","-fno-strict-aliasing","-I",str(repo/"dev/src"),
        "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
    report={"scope":"actual-current-cp144-native-cpu-text-parser-provider-compile-only",
        "sourceInventoryRow":rows[0],"priorInventory":str(inventory),"textReaderPrior":str(prior),
        "actualPriorDemands":sorted(demands),"currentSourceBytes":src.stat().st_size,"argv":argv,
        "strict":False,"typedExportRequested":False,"typedProofAccepted":False,"gpu":False,
        "link":False,"target":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        report["status"]=status;(out/"observation.json").write_text(json.dumps(report,indent=2))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve","-s","8192","-o",str(trace),*argv],
        cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,
        capture_output=True,timeout=180)
    report.update(rc=q.returncode,elapsedNs=time.monotonic_ns()-t,objectExists=obj.exists())
    (out/"production.stdout").write_bytes(q.stdout);(out/"production.stderr").write_bytes(q.stderr)
    (out/"production.exit").write_text(str(q.returncode))
    assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[argv[0]]
    if q.returncode:
        assert not obj.exists();save("production-refused");print(json.dumps(report));return 2
    data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",data,16)==(1,62)
    d=json.loads(dep.read_text())
    assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
    report.update(objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    for filename,command in (("production.defined.txt",["nm","-gC","--defined-only",str(obj)]),
        ("production.imports.txt",["nm","-uC",str(obj)]),
        ("production.elf.txt",["readelf","-SWsrg",str(obj)])):
        r=subprocess.run(command,capture_output=True,check=True);(out/filename).write_bytes(r.stdout)
    defined=(out/"production.defined.txt").read_text().splitlines()
    imports=(out/"production.imports.txt").read_text().splitlines()
    raw=subprocess.check_output(["nm","-g","--defined-only",str(obj)],text=True)
    (out/"production.defined.mangled.txt").write_text(raw)
    strong=[v for v in raw.splitlines() if len(v.split())==3 and v.split()[1]=="T" and v.split()[2] in demands]
    report["demandedStrongDefinitions"]=strong
    report["projectImports"]=[v for v in imports if "cxc::" in v or "lowir::" in v or "lowir_model::" in v or "Arena::" in v]
    report["namedImports"]=len(imports)
    if len(strong)!=3 or {v.split()[2] for v in strong}!=demands:
        save("production-missing-demanded-export");print(json.dumps(report));return 2
    save("production-compiled");print(json.dumps(report));return 0
if __name__=="__main__":raise SystemExit(main())
