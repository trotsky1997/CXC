#!/usr/bin/env python3
"""One unchanged actual original identifier-run lookup provider ordinary CPU compile."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","inventory","prior-hints","prior-quoted","prior-refusal","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
def load(path):return json.loads(path.read_text())
inv=load(a.inventory.resolve(strict=True))
rows=[x for x in inv["sourceInventory"] if x["id"]=="gpu_compile/native_identifier_run_lookup"]
assert inv["sourceCount"]==709 and len(rows)==1;row=rows[0]
src=root/"dev/src/gpu_compile/native_identifier_run_lookup.cpp"
assert row["flags"]==[] and row["sourceBytes"]==3834 and src.stat().st_size==3854
assert row["source"]==str(src) and row["relative"]=="dev/src/gpu_compile/native_identifier_run_lookup.cpp"
prior=a.prior_hints.resolve(strict=True);h=load(prior/"observation.json")
assert h["scope"]=="ordinary-native-original-native-lexical-hints" and h["rc"]==0 and not h["strictClaim"]
assert h["sourceBytes"]==4832 and h["objectBytes"]==137288
assert h["linkActions"]==h["targetActions"]==0 and (prior/"actual.obj").stat().st_size==137288
# Actual typed facts use the <constructor> entity name in this header.
symbols={"<constructor>":"_ZN3cxc11gpu_compile25NativeIdentifierRunLookupC1ESsNS0_14IdentifierRunsE",
         "find":"_ZNK3cxc11gpu_compile25NativeIdentifierRunLookup4findEmRSt17basic_string_viewIcSt11char_traitsIcEE"}
assert set(symbols.values())<=set(h["namedPhysicalImports"])
# The previous actual sibling provider establishes the current causal
# stage sequence, not a linked API. Final CP72 matching selected driver.
quoted=a.prior_quoted.resolve(strict=True);sp=load(quoted/"observation.json")
assert sp["scope"]=="ordinary-native-original-simple-quoted-runs" and sp["rc"]==0 and not sp["strictClaim"]
assert sp["sourceBytes"]==3417 and sp["objectBytes"]==46584
assert sp["linkActions"]==sp["targetActions"]==0 and (quoted/"actual.obj").stat().st_size==46584
refusal=a.prior_refusal.resolve(strict=True);f=load(refusal/"observation.json")
assert f["scope"]=="ordinary-native-original-identifier-run-lookup" and f["rc"]==1
assert f["row"]==row and f["sourceBytes"]==3834 and f["linkActions"]==f["targetActions"]==0
assert not f["strictClaim"] and not (refusal/"actual.obj").exists()
q=f["actualDiagnostics"]
assert q["complete"] and not q["accepted"] and q["diagnosticCount"]==1
e=q["diagnostics"][0];loc=e["location"]
assert e["stage"]=="semantic" and e["message"]=="undeclared name"
assert loc["file"]==str(src) and loc["line"]==42 and loc["column"]==15
assert e["range"]["end"]["column"]==17
assert src.read_text().count("#include <utility>")==1 and src.read_text().count("std::move(")==2
assert sdk.name.startswith("installed-g1-cp73-") or str(driver)==f["argv"][0]
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src"),*row["flags"],"--typed-facts="+str(typed),
      "--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
trace=out/"compile.trace";start=time.monotonic_ns()
q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                  "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
elapsed=time.monotonic_ns()-start
(out/"stdout").write_bytes(q.stdout);(out/"stderr").write_bytes(q.stderr)
obs={"scope":"ordinary-native-original-identifier-run-lookup","row":row,"inventory":str(a.inventory),
     "priorHints":str(prior),"priorQuoted":str(quoted),"priorOriginalRefusal":str(refusal),"source":str(src),"sourceBytes":3854,"recordedInventorySourceBytes":3834,
     "inventoryFlags":[],"argv":argv,"attempted":1,"rc":q.returncode,"elapsedNs":elapsed,"linkActions":0,
     "targetActions":0,"strictClaim":False}
def save():(out/"observation.json").write_text(json.dumps(obs,indent=2)+"\n")
save()
assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[argv[0]]
assert "execveat(" not in trace.read_text() and "connect(" not in trace.read_text()
if q.returncode:
    assert not obj.exists()
    if diag.exists():obs["actualDiagnostics"]=load(diag)
    save();print(json.dumps(obs));print(q.stderr.decode(errors="replace"));raise SystemExit(1)
t=load(typed);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
with obj.open("rb") as f:h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
assert d["objectBytes"]==obj.stat().st_size
physical=set()
for x in d["inputs"]:
    path=Path(x["path"]);st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"])
    physical.add(path.resolve(strict=True))
header=root/"dev/src/gpu_compile/native_identifier_run_lookup.hpp"
assert {src,header,root/"dev/src/gpu_compile/identifier_runs.hpp",root/"dev/src/gpu_compile/stages.hpp",sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/utility"}<=physical
assert all(x.is_relative_to(root/"dev/src") or x.is_relative_to(sdk/"sysroot") for x in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
ids={x["entityId"] for x in t["declarations"] if Path(x["file"]).resolve()==header}
for name,symbol in symbols.items():
    assert any(e["name"]==name and e["kind"]=="function" and e["defined"] and e["id"] in ids for e in t["entities"])
    assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"$",raw,re.M)
imports=re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)
rel=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
assert not rel or (set(rel)=={"R_X86_64_TPOFF32"} and re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M))
obs.update({"objectBytes":obj.stat().st_size,"typedWork":t["work"],"lowering":t["lowering"],
            "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
            "actualExports":symbols,"namedPhysicalImports":imports,"actualEhTpoff32":len(rel)})
save();print(json.dumps(obs))
