#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Current CP144 actual original Native posttoken owner compile-only gate."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-tokenizer","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--owners",nargs="+",choices=("identifier_table","text_literal","number_literal","string_concatenation"),required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
assert len(set(a.owners))==len(a.owners)
def load(p):return json.loads(p.read_text())
prior=a.prior_tokenizer.resolve(strict=True);po=load(prior/"observation.json")
assert po["scope"]=="ordinary-native-posttoken-matching-tokenizer"
assert Path(po["selectedSdk"]).name=="installed-g1-cp103-provider-preopt-data-runtime"
assert po["rc"]==0 and po["attempted"]==1 and po["sourceBytes"]==12049
assert po["objectBytes"]==(prior/"actual.obj").stat().st_size==38512
assert po["linkActions"]==po["targetActions"]==0 and not po["strictClaim"]
assert Path(po["argv"][0]).resolve()!=driver
# Historical actual demand establishes which source owner to probe, not
# compatibility or current physical closure. No historical object is passed
# to this compiler or any linker.
number={"_Z14ClassifyBitIntPKcjj13NumberDialect","_Z14ClassifyNumberPKcj13NumberDialectN12target_model6TargetE",
        "_Z17ScanFloatingValuePKcj15FundamentalTypeRSsPhN12target_model6TargetE"}
text={"_Z17StringElementType14EncodingPrefix","_Z24EvaluateCharacterLiteralPKcj16CharacterDialectbhb"}
identifier={"_ZN15IdentifierTable6internEPKcj"}
concat={"_ZN21StringLiteralSequence11concatenateEv","_ZN21StringLiteralSequence3addEPKcj","_ZN21StringLiteralSequence5clearEv"}
assert number|text|identifier|concat<=set(po["namedPhysicalImports"])
raw=(prior/"physical-symbols.txt").read_text()
for sym in number|text|identifier|concat:assert re.search(r"\bUND[ \t]+"+re.escape(sym)+r"[ \t]*$",raw,re.M)
all_spec={
 "identifier_table":("lex/identifier_table",3786,identifier),
 "text_literal":("lex/text_literal",11558,text),
 "number_literal":("lex/number_literal",21948,number),
 "string_concatenation":("lex/string_concatenation",4277,concat),
}
spec=[];rows={}
for name in a.owners:
    role,n,funcs=all_spec[name]
    src=root/"dev/src"/(role+".cpp")
    assert src.is_file() and src.stat().st_size==n
    rows[role]={"source":str(src),"relative":str(src.relative_to(root)),"flags":[],
                "sourceBytes":n,"historicalDemand":sorted(funcs)}
    spec.append((name,role,n,funcs,set()))
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start_all=time.monotonic_ns()
summary={"scope":"ordinary-native-current-posttoken-owners","historicalTokenizer":str(prior),
         "historicalSelectedSdk":po["selectedSdk"],"historicalObjectsUsed":False,
         "selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,"actions":{},
         "requestedOwners":a.owners,"stopOnFirstRefusal":True,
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
