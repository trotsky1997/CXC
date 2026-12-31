#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual original ordinary compile after separately retained optional typed report budget refusal."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-budget","directory"):p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
src=root/"dev/cppgm.cpp";assert src.stat().st_size==66575
prior=a.prior_budget.resolve(strict=True);old=json.loads((prior/"observations.json").read_text())["actions"]["compile"]
diag=json.loads((prior/"diagnostics.json").read_text())
assert old["rc"]==1 and old["argv"][0]==str(driver) and "-Dmain=cxc_native_main" in old["argv"]
assert (prior/"compile.stderr").read_text()=="ERROR: native typed facts entity identity budget exceeded\n"
assert diag["diagnosticCount"]==1 and not diag["accepted"] and diag["complete"] and diag["diagnostics"][0]["message"]=="native typed facts entity identity budget exceeded"
assert not (prior/"actual.obj").exists() and not (prior/"typed.json").exists()
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
obj=out/"actual.obj";deps=out/"dependencies.json";gfile=out/"diagnostics.json"
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src"),"-Dmain=cxc_native_main"]
argv=[*base,"--dependency-facts="+str(deps),"--diagnostic-facts="+str(gfile),"-c",str(src),"-o",str(obj)]
assert old["argv"][:len(base)]==base
assert len([x for x in old["argv"] if x.startswith("--typed-facts=")])==1
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
ob={"scope":"ordinary-native-original-cppgm-dependency-diagnostic-evidence-only","selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,
    "source":str(src),"sourceBytes":src.stat().st_size,"priorBudgetReceipt":str(prior),"argv":argv,"attempted":1,
    "typedFactsRequested":False,"typedFactsVerified":False,"priorTypedFactsBudgetRefusal":True,
    "strictClaim":False,"wholeToolVerified":False,"linkActions":0,"targetActions":0}
def save():(out/"observation.json").write_text(json.dumps(ob,indent=2)+"\n")
save();trace=out/"compile.trace";start=time.monotonic_ns()
q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(trace),*argv],
    cwd=out,env=env,capture_output=True,timeout=120)
ob.update(rc=q.returncode,elapsedNs=time.monotonic_ns()-start)
(out/"stdout").write_bytes(q.stdout);(out/"stderr").write_bytes(q.stderr);save()
tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[str(driver)] and "execveat(" not in tr and "connect(" not in tr
if q.returncode:
    assert not obj.exists()
    if gfile.exists():ob["actualDiagnostics"]=json.loads(gfile.read_text())
    save();print(json.dumps(ob));print(q.stderr.decode(errors="replace"));raise SystemExit(1)
d,g=(json.loads(x.read_text()) for x in (deps,gfile))
assert d["accepted"] and d["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
with obj.open("rb") as f:h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
assert d["objectBytes"]==obj.stat().st_size
actual=set()
for row in d["inputs"]:
    p=Path(row["path"]);s=p.stat();assert (s.st_dev,s.st_ino,s.st_size)==(row["device"],row["inode"],row["bytes"]);actual.add(p.resolve(strict=True))
assert {src,root/"dev/src/driver/source_macro_prefix.h",root/"dev/src/support/memory/zeroed_slots.h",
        root/"dev/src/sema/native_expected_constraint_observations.h",root/"dev/src/support/cppgm_counted_io.h"}<=actual
assert all(x.is_relative_to(root) or x.is_relative_to(sdk/"sysroot") for x in actual)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
symbol="_Z15cxc_native_mainiPPc"
assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(symbol)+r"$",raw,re.M)
ob.update(objectBytes=obj.stat().st_size,actualStrongRole=symbol,namedPhysicalImports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
          dependencyWork={k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")})
save();print(json.dumps(ob))
