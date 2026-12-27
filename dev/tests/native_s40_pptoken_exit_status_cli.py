#!/usr/bin/env python3
"""Actual concrete pptoken batch exit statuses, no prior I/O controls replay."""
import argparse,collections,json,os,re,select,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-refusal","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--expected-sdk",required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
assert sdk.name==a.expected_sdk and (sdk.name=="installed-g1-cp102-provider-function-source-byte-vector-runtime" or sdk.name.startswith("installed-g1-cp103-"))
root=a.source_root.resolve(strict=True);prior=a.prior_refusal.resolve(strict=True)
def load(p):return json.loads(p.read_text())
pr=load(prior/"observation.json")
assert pr["scope"]=="ordinary-native-original-pptoken-counted-io" and pr["attempted"]==1 and pr["rc"]==1
assert pr["sourceBytes"]==1843 and pr["linkActions"]==pr["targetActions"]==0 and not (prior/"actual.obj").exists()
(diag0,)=pr["actualDiagnostics"]["diagnostics"]
assert diag0["stage"]=="semantic" and diag0["message"]=="undeclared name"
assert (diag0["location"]["line"],diag0["location"]["column"])==(32,53)
fixture=root/"dev/tests/fixtures/native_pptoken_exit_status/main.cpp"
header=root/"dev/src/support/pptoken_io.h";entry=root/"dev/pptoken.cpp"
assert "constexpr int exit_status(bool accepted) noexcept { return accepted?0:1; }" in header.read_text()
assert entry.read_text().count("cxc::pptoken_io::exit_status(")==4 and "EXIT_SUCCESS" not in entry.read_text() and "EXIT_FAILURE" not in entry.read_text()
assert "return CPPGM_EXIT_INTERNAL_ERROR;" in entry.read_text()
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);started=time.monotonic_ns()
obs={"scope":"ordinary-native-pptoken-exit-status","priorRefusal":str(prior),"fixture":str(fixture),"strictClaim":False,
     "wholeToolVerified":False,"actions":{}}
def save():(out/"observation.json").write_text(json.dumps(obs,indent=2)+"\n")
save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src")]
def traced(label,argv,events):
    return ["/usr/bin/strace","-f","-qq","-s","4096","-e","trace="+events,"-o",str(out/(label+".trace")),*map(os.fspath,argv)]
def record(label,argv,rc,stdout,stderr,start):
    (out/(label+".stdout")).write_bytes(stdout);(out/(label+".stderr")).write_bytes(stderr)
    obs["actions"][label]={"argv":list(map(os.fspath,argv)),"rc":rc,"elapsedNs":time.monotonic_ns()-start};save()
    tr=(out/(label+".trace")).read_text()
    assert re.findall(r'execve\("([^"]+)"',tr)==[os.fspath(argv[0])] and "execveat(" not in tr and "connect(" not in tr
    return tr
def run(label,argv,rc,events="execve,execveat,connect",data=None,stdin=None,stdout=None):
    start=time.monotonic_ns()
    opts={"input":data} if data is not None else ({"stdin":stdin} if stdin is not None else {})
    q=subprocess.run(traced(label,argv,events),cwd=out,env=env,stdout=subprocess.PIPE if stdout is None else stdout,
                     stderr=subprocess.PIPE,timeout=120,**opts)
    tr=record(label,argv,q.returncode,q.stdout or b"",q.stderr,start)
    assert q.returncode==rc,(label,q.returncode,q.stdout,q.stderr)
    return q,tr
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("compile",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",fixture,"-o",obj],0)
t=load(typed);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"] and g["accepted"] and g["diagnosticCount"]==0
assert d["objectBytes"]==obj.stat().st_size
physical=set()
for row in d["inputs"]:
    path=Path(row["path"]);st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    physical.add(path.resolve(strict=True))
assert {fixture,header}<=physical
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
imports=set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))
assert "fgetc" in imports and "ferror" in imports
assert any("output_write" in n for n in imports) and any("output_flush" in n for n in imports)
assert not any("basic_ostream" in n or "basic_istream" in n for n in imports)
obs.update({"objectBytes":obj.stat().st_size,"actualImports":sorted(imports),"typedWork":t["work"],
    "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")}});save()
app=out/"witness.app";lh=out/"link.json"
run("internal-link",[*base,obj,"--linker=cxclinker","--link-facts",lh,"-o",app],0)
proof=load(lh)["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
assert proof["sdkRoot"]==str(sdk) and proof["sdkOutputMembersSelected"]>0 and proof["sdkStdioMembersSelected"]>0
with app.open("rb") as f:h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(2,62)
obs.update({"imageBytes":app.stat().st_size,"linkProof":proof});save()
events="execve,execveat,connect,read,write,mmap,munmap"
def balance(label,tr):
    maps=re.findall(r"\bmmap\(NULL,\s*(\d+), [^\n]*MAP_ANONYMOUS[^\n]*\)\s*=\s*(0x[0-9a-f]+)",tr)
    unmaps=re.findall(r"\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s*=\s*0",tr)
    assert collections.Counter((addr,n) for n,addr in maps)==collections.Counter(unmaps)
    obs["actions"][label].update({"ownerMappings":len(maps),"ownerReleases":len(unmaps),"ownerBytes":sum(int(n) for n,_ in maps)});save()
def read_returns(tr):
    return [int(x) for x in re.findall(r"\bread\(0, [^\n]*\)\s*=\s*(-?\d+)",tr)]
q,tr=run("success",[app],0,events,data=b"")
assert q.stdout==q.stderr==b"" and read_returns(tr)==[0];balance("success",tr)
with open("/dev/full","wb") as f:q,tr=run("failure",[app],1,events,data=b"\n",stdout=f)
assert q.stderr==b"" and re.search(r"\bwrite\(1, [^\n]*\)\s*=\s*-1 ENOSPC",tr);balance("failure",tr)
obs.update({"actualProcessStatuses":[0,1],"internalErrorContract":70,"elapsedNs":time.monotonic_ns()-started});save()
print(json.dumps(obs))
