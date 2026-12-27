#!/usr/bin/env python3
"""Direct actual counted token/debug and unsupported batch boundary gate."""
import argparse,collections,json,os,re,select,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-refusal","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
assert sdk.name=="installed-g1-cp102-provider-function-source-byte-vector-runtime"
root=a.source_root.resolve(strict=True);prior=a.prior_refusal.resolve(strict=True)
def load(p):return json.loads(p.read_text())
pr=load(prior/"observation.json")
assert pr["scope"]=="ordinary-native-original-migrated-pptoken-entry" and pr["attempted"]==1 and pr["rc"]==1
assert pr["sourceBytes"]==1773 and pr["linkActions"]==pr["targetActions"]==0 and not (prior/"actual.obj").exists()
(diag0,)=pr["actualDiagnostics"]["diagnostics"]
assert diag0["stage"]=="preprocess" and diag0["message"]=="include file not found"
assert (diag0["location"]["line"],diag0["location"]["column"])==(1,2)
fixture=root/"dev/tests/fixtures/native_pptoken_counted_io/main.cpp"
header=root/"dev/src/support/pptoken_io.h";debug=root/"dev/src/preprocess/tokens/DebugPPTokenStream.h"
assert "std::fgetc(input)" in header.read_text() and "good_=true" in debug.read_text()
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);started=time.monotonic_ns()
obs={"scope":"ordinary-native-pptoken-counted-boundary","priorRefusal":str(prior),"fixture":str(fixture),"strictClaim":False,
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
assert {fixture,debug,header}<=physical
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
imports=set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))
assert "fgetc" in imports and "ferror" in imports
assert any("output_write" in n for n in imports) and any("output_unsigned_decimal" in n for n in imports) and any("output_flush" in n for n in imports)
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
q,tr=run("events",[app,"tokens"],42,events)
names=[b"header-name",b"identifier",b"pp-number",b"character-literal",b"user-defined-character-literal",
       b"string-literal",b"user-defined-string-literal",b"preprocessing-op-or-punc",b"non-whitespace-character"]
expected=b"whitespace-sequence 0 \nnew-line 0 \n"
for n in names:
    data=b"1234567890123" if n==b"pp-number" else b"" if n==b"non-whitespace-character" else b"A\x00\xff"
    expected+=n+b" "+str(len(data)).encode()+b" "+data+b"\n"
expected+=b"eof\n"
assert q.stdout==expected and q.stderr==b"";balance("events",tr)
q,tr=run("diagnostic",[app,"stderr"],42,events)
assert q.stdout==b"" and q.stderr==b"ERROR: <stdin>:X\x00\xff\ninternal compiler error: message\n";balance("diagnostic",tr)
q,tr=run("empty",[app,"batch"],42,events,data=b"")
assert q.stdout==q.stderr==b"" and read_returns(tr)==[0];balance("empty",tr)
# Keep the writer open through every response; a count-filling bulk fread
# would deadlock here. No fake protocol/input or read-ahead.
label="interactive";argv=[app,"batch"];start=time.monotonic_ns();answer=b"EXIT_NOT_IMPLEMENTED\n"
q=subprocess.Popen(traced(label,argv,events),cwd=out,env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
observed=b""
try:
    for payload in (b"\n",b"x\x00\xff\n"):
        q.stdin.write(payload);q.stdin.flush()
        got=b"";deadline=time.monotonic()+5
        while len(got)<len(answer):
            left=deadline-time.monotonic()
            assert left>0 and select.select([q.stdout],[],[],left)[0],"no live-pipe response before EOF"
            chunk=os.read(q.stdout.fileno(),len(answer)-len(got));assert chunk
            got+=chunk
        assert got==answer;observed+=got
    q.stdin.write(b"final");q.stdin.close();q.stdin=None
    rest,stderr=q.communicate(timeout=5);observed+=rest
except BaseException:
    q.kill();q.wait(timeout=5);raise
tr=record(label,argv,q.returncode,observed,stderr,start)
assert q.returncode==42 and observed==answer*3 and stderr==b""
rr=read_returns(tr);assert rr==[1]*10+[0],rr
obs["actions"][label].update({"actualReadReturns":rr,"liveWriterResponses":2,"finalUnterminatedResponses":1});save()
balance(label,tr)
with open("/dev/null","wb") as f:q,tr=run("input-error",[app,"error"],42,events,stdin=f)
assert q.stdout==q.stderr==b"" and re.search(r"\bread\(0, [^\n]*\)\s*=\s*-1 EBADF",tr);balance("input-error",tr)
with open("/dev/full","wb") as f:q,tr=run("output-error",[app,"fail"],42,events,stdout=f)
assert q.stderr==b"" and re.search(r"\bwrite\(1, [^\n]*\)\s*=\s*-1 ENOSPC",tr);balance("output-error",tr)
with open("/dev/full","wb") as f:q,tr=run("batch-output-error",[app,"error"],42,events,data=b"\n",stdout=f)
assert q.stderr==b"" and re.search(r"\bwrite\(1, [^\n]*\)\s*=\s*-1 ENOSPC",tr);balance("batch-output-error",tr)
obs.update({"eventBytes":len(expected),"eventCount":12,"batchPayloadBytes":10,"elapsedNs":time.monotonic_ns()-started});save()
print(json.dumps(obs))
