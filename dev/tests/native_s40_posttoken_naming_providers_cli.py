#!/usr/bin/env python3
"""Two actual naming providers demanded by original counted PostTokenWriter, matching CP103."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-writer","prior-token-kind","prior-fundamental","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp103-provider-preopt-data-runtime"
def load(p):return json.loads(p.read_text())
prior=a.prior_writer.resolve(strict=True);po=load(prior/"observation.json")
assert po["scope"]=="ordinary-native-original-posttoken-counted-writer"
assert po["rc"]==0 and po["attempted"]==1 and po["selectedSdk"]==str(sdk)
assert po["sourceBytes"]==4076 and po["objectBytes"]==(prior/"actual.obj").stat().st_size==31336
assert po["linkActions"]==po["targetActions"]==0 and not po["strictClaim"]
token="_Z13TokenKindName9TokenKind";fundamental="_Z19FundamentalTypeName15FundamentalType"
assert {token,fundamental}<=set(po["namedPhysicalImports"])
raw=(prior/"physical-symbols.txt").read_text()
for sym in (token,fundamental):assert re.search(r"\bUND[ \t]+"+sym+r"[ \t]*$",raw,re.M)
spec=[("token_kind","lex/token_kind",13685,{token},set()),
      ("fundamental_type","types/fundamental_type",5544,{fundamental},set())]
oldspec=[(a.prior_token_kind,"token_kind",13685,30496,"cp44-declval-array-constructible-runtime",token),
         (a.prior_fundamental,"types/fundamental_type",5544,6696,"cp48-mixed-literal-signedness-phi-x87-runtime",fundamental)]
rows={}
for (receipt,oldrole,n,size,version,required),(name,role,_,_,_) in zip(oldspec,spec):
    r=receipt.resolve(strict=True);o=load(r/"observation.json")
    (ob,)=[x for x in o["orderedActions"] if x["name"]==oldrole]
    assert ob["attempted"]==1 and ob["returnCode"]==0 and ob["sourceBytes"]==n
    assert ob["inventoryFlags"]==[] and ob["linkActions"]==ob["targetActions"]==0 and not ob["strictClaim"]
    assert Path(ob["argv"][0]).parent.parent.name=="installed-g1-"+version and ob["argv"][0]!=str(driver)
    assert ob["files"]["actual.obj"]==(r/name/"actual.obj").stat().st_size==size
    raw=(r/name/"physical-symbols.txt").read_text()
    assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(required)+r"$",raw,re.M)
    src=root/"dev/src"/(role+".cpp");assert str(src)==ob["source"] and src.stat().st_size==n
    rows[role]={"source":ob["source"],"relative":str(src.relative_to(root)),"flags":ob["inventoryFlags"],"sourceBytes":ob["sourceBytes"],"priorReceipt":str(r),"priorActionName":oldrole}
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start_all=time.monotonic_ns()
summary={"scope":"ordinary-native-posttoken-naming-providers","priorWriter":str(prior),
         "priorDifferentSdkProviders":[str(a.prior_token_kind),str(a.prior_fundamental)],"selectedSdk":str(sdk),"actions":{},
         "linkActions":0,"targetActions":0,"strictClaim":False,"wholeToolVerified":False}
def save():(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src")]
for name,role,n,funcs,objects in spec:
    row=rows[role];src=root/row["relative"];folder=out/name;folder.mkdir()
    obj=folder/"actual.obj";typed=folder/"typed.json";deps=folder/"dependencies.json";diag=folder/"diagnostics.json"
    argv=[*base,*row["flags"],"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
          "--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
    trace=folder/"compile.trace";start=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
        "-o",str(trace),*argv],cwd=folder,env=env,capture_output=True,timeout=120)
    elapsed=time.monotonic_ns()-start
    (folder/"stdout").write_bytes(q.stdout);(folder/"stderr").write_bytes(q.stderr)
    ob={"row":row,"source":str(src),"sourceBytes":n,"argv":argv,"attempted":1,"rc":q.returncode,"elapsedNs":elapsed,
        "linkActions":0,"targetActions":0,"strictClaim":False}
    summary["actions"][name]=ob
    def record():
        (folder/"observation.json").write_text(json.dumps(ob,indent=2)+"\n");save()
    record()
    tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[argv[0]] and "execveat(" not in tr and "connect(" not in tr
    if q.returncode:
        assert not obj.exists()
        if diag.exists():ob["actualDiagnostics"]=load(diag)
        record();print(json.dumps(summary));print(q.stderr.decode(errors="replace"));raise SystemExit(1)
    t=load(typed);d=load(deps);g=load(diag)
    assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
    assert d["objectBytes"]==obj.stat().st_size
    physical=set()
    for x in d["inputs"]:
        path=Path(x["path"]);st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"])
        physical.add(path.resolve(strict=True))
    header=src.with_suffix(".h")
    assert {src,header}<=physical
    assert all(x.is_relative_to(root/"dev/src") or x.is_relative_to(sdk/"sysroot") for x in physical)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (folder/"physical-symbols.txt").write_text(raw)
    for sym in funcs:assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(sym)+r"$",raw,re.M)
    for sym in objects:assert re.search(r"\bOBJECT\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(sym)+r"$",raw,re.M)
    tls=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
    assert not tls or (set(tls)=={"R_X86_64_TPOFF32"} and re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M))
    ob.update({"objectBytes":obj.stat().st_size,"actualStrongFunctions":sorted(funcs),"actualStrongObjects":sorted(objects),
               "actualEhTpoff32":len(tls),"namedPhysicalImports":sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
               "typedWork":t["work"],"lowering":t["lowering"],
               "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")}})
    record()
summary["elapsedNs"]=time.monotonic_ns()-start_all;save();print(json.dumps(summary))
