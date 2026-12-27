#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One actual unchanged current CP144 Native NameTable constructor provider."""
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
    src=repo/"dev/src/lowir/name_table.cpp"
    assert src.stat().st_size==2158
    inventory=Path("/evidence/S40/receipts/cxc-full-selected-g1-cp31-void-pack-role-filesystem/receipt.json")
    def find(x):
        if isinstance(x,list):
            return [r for v in x for r in find(v)]
        if isinstance(x,dict):
            if x.get("relative")=="dev/src/lowir/name_table.cpp":return [x]
            return [r for v in x.values() for r in find(v)]
        return []
    rows=find(json.loads(inventory.read_text()))
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["sourceBytes"]==2158 and rows[0]["source"]==str(src)
    prior=repo.parent/"work/cp148-program-current-provider/receipts"
    caller=json.loads((prior/"observation.json").read_text())
    assert caller["status"]=="production-compiled" and caller["rc"]==0 and caller["argv"][0]==str(driver)
    assert caller["objectBytes"]==(prior/"production.obj").stat().st_size==352264
    demand="lowir::NameTable::NameTable(Arena&)"
    assert any(line.strip()=="U "+demand for line in (prior/"production.imports.txt").read_text().splitlines())
    mangled="_ZN5lowir9NameTableC1ER5Arena"
    actual=subprocess.run(["nm","-u",str(prior/"production.obj")],capture_output=True,check=True)
    assert any(line.strip()=="U "+mangled for line in actual.stdout.decode().splitlines())
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json"
    trace=out/"production.trace"
    argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-nostdinc","-nostdinc++","-O0","-fno-strict-aliasing","-I",str(repo/"dev/src"),
        "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
    report={"scope":"actual-current-cp144-native-cpu-name-table-provider-compile-only",
        "sourceInventoryRow":rows[0],"priorInventory":str(inventory),"actualCallerPrior":str(prior),
        "actualPriorDemand":demand,"actualPriorMangledDemand":mangled,"currentSourceBytes":src.stat().st_size,"argv":argv,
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
        ("production.defined.mangled.txt",["nm","-g","--defined-only",str(obj)]),
        ("production.elf.txt",["readelf","-SWsrg",str(obj)])):
        r=subprocess.run(command,capture_output=True,check=True);(out/filename).write_bytes(r.stdout)
    defined=(out/"production.defined.txt").read_text().splitlines()
    imports=(out/"production.imports.txt").read_text().splitlines()
    report["demandedStrongDefinitions"]=[v for v in (out/"production.defined.mangled.txt").read_text().splitlines() if " T "+mangled==v[v.find(" T "):]]
    report["constructorDemangledDefinitions"]=[v for v in defined if " T "+demand==v[v.find(" T "):]]
    report["projectImports"]=[v for v in imports if "cxc::" in v or "lowir::" in v or "lowir_model::" in v or v.strip()=="U Arena::allocate_slow(unsigned long, unsigned long)"]
    report["namedImports"]=len(imports)
    if len(report["demandedStrongDefinitions"])!=1:
        save("production-missing-demanded-export");print(json.dumps(report));return 2
    save("production-compiled");print(json.dumps(report));return 0
if __name__=="__main__":raise SystemExit(main())
