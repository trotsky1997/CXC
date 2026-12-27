#!/usr/bin/env python3
"""One actual original Unicode identifier provider compile; no link."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
src=root/"dev/src/support/unicode/identifier.cpp"
assert src.stat().st_size==9272
source=src.read_text()
for n in ("kDecompositions","kCompositions"):
    assert n+" + sizeof("+n+") / sizeof("+n+"[0])" in source
    assert "std::begin("+n+")" not in source and "std::end("+n+")" not in source
tables={root/"dev/src/support/unicode/character_names.inc":1152091,
        root/"dev/src/support/unicode/identifier_data.inc":149856}
assert all(q.stat().st_size==n for q,n in tables.items())
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(k,None)
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src"),"--typed-facts="+str(typed),
      "--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
trace=out/"compile.trace";start=time.monotonic_ns()
q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                  "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=180)
dt=time.monotonic_ns()-start
(out/"stdout").write_bytes(q.stdout);(out/"stderr").write_bytes(q.stderr)
raw=trace.read_text()
obs={"scope":"ordinary-native-original-unicode-identifier","source":str(src),"sourceBytes":src.stat().st_size,
     "inventoryFlags":[],"argv":argv,"attempted":1,"rc":q.returncode,"elapsedNs":dt,
     "linkActions":0,"targetActions":0,"strictClaim":False}
(out/"observation.json").write_text(json.dumps(obs,indent=2)+"\n")
assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
if q.returncode:
    assert not obj.exists()
    print(json.dumps(obs));print(q.stderr.decode(errors="replace"))
    raise SystemExit(1)
t=json.loads(typed.read_text());d=json.loads(deps.read_text());g=json.loads(diag.read_text())
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
physical=set()
for row in d["inputs"]:
    q=Path(row["path"]);st=q.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    physical.add(q.resolve(strict=True))
assert {src,*tables}<=physical
assert all(q.is_relative_to(root/"dev/src") or q.is_relative_to(sdk/"sysroot") for q in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
exports=[]
for name in ("NamedCharacter","Properties","append","normalized"):
    assert any(e["name"]==name and e["kind"]=="function" and e["defined"] for e in t["entities"]),name
    matches=[l for l in raw.splitlines() if "FUNC" in l and "GLOBAL" in l and "UND" not in l and name in l]
    assert matches,name
    exports+=matches
obs.update({"objectBytes":obj.stat().st_size,"typedWork":t["work"],"lowering":t["lowering"],
            "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
            "actualTables":{str(p):n for p,n in tables.items()},"actualExports":exports,
            "namedPhysicalImports":re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)})
(out/"observation.json").write_text(json.dumps(obs,indent=2)+"\n");print(json.dumps(obs))
