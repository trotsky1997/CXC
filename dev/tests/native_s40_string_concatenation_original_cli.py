#!/usr/bin/env python3
"""One causal actual ordinary Native original lex/string_concatenation compile."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","inventory","prior","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp52-unexpected-access-enum-reaching-runtime"
def load(path):return json.loads(path.read_text())
inventory=load(a.inventory.resolve(strict=True))
assert inventory["sourceCount"]==709
rows=[x for x in inventory["sourceInventory"] if x["id"]=="lex/string_concatenation"]
assert len(rows)==1;row=rows[0]
src=root/"dev/src/lex/string_concatenation.cpp"
assert row["source"]==str(src) and row["relative"]=="dev/src/lex/string_concatenation.cpp"
assert row["flags"]==[] and row["sourceBytes"]==src.stat().st_size==4277
prior=a.prior.resolve(strict=True); prev=load(prior/"observation.json")
assert prev["scope"]=="ordinary-native-retained-literal-api" and not prev["strictClaim"]
assert not prev["providerCompileReplayed"] and len(prev["providers"])==8
assert prev["actions"]["target"]["rc"]==42 and prev["linkProof"]["accepted"]
assert prev["runtimeGroups"]=={"charClassBoundaryGroups":9,"unicodeUtf8BoundaryGroups":14,"numberTextGroups":16}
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
obs={"scope":"ordinary-native-original-string-concatenation","row":row,"inventory":str(a.inventory),
     "priorLiteralClosure":str(prior),"source":str(src),"sourceBytes":4277,"inventoryFlags":[],
     "argv":argv,"attempted":1,"rc":q.returncode,"elapsedNs":elapsed,"linkActions":0,"targetActions":0,
     "strictClaim":False}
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
assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
physical=set()
for dep in d["inputs"]:
    path=Path(dep["path"]);st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(dep["device"],dep["inode"],dep["bytes"])
    physical.add(path.resolve(strict=True))
expected={src,*[root/"dev/src"/h for h in ("lex/string_concatenation.h","lex/text_literal.h",
                                           "lex/ud_suffix.h","support/unicode/utf8.h")]}
assert expected<=physical and all(x.is_relative_to(root/"dev/src") or x.is_relative_to(sdk/"sysroot") for x in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
exports={"clear":"_ZN21StringLiteralSequence5clearEv","add":"_ZN21StringLiteralSequence3addEPKcj",
         "concatenate":"_ZN21StringLiteralSequence11concatenateEv"}
for name,symbol in exports.items():
    assert any(e["name"]==name and e["kind"]=="function" and e["defined"] for e in t["entities"])
    assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"$",raw,re.M)
imports=re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)
obs.update({"objectBytes":obj.stat().st_size,"typedWork":t["work"],"lowering":t["lowering"],
            "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
            "actualExports":exports,"namedPhysicalImports":imports})
save();print(json.dumps(obs))
