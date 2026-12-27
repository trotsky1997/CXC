#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual current Native leaf owners demanded by CP145/146 posttoken objects."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-identifier","prior-remaining","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--prior-leaves",type=Path)
p.add_argument("--owners",nargs="+",choices=("utf8","ud_suffix","unicode_identifier","interchange_float",
    "fundamental_type","token_kind","arena","char_classes"),required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
assert len(set(a.owners))==len(a.owners)
char_gate="char_classes" in a.owners
assert (char_gate and a.owners==["char_classes"] and a.prior_leaves is not None) or (not char_gate and a.prior_leaves is None)
def load(p):return json.loads(p.read_text())
prior=a.prior_remaining.resolve(strict=True)
actual=[a.prior_identifier.resolve(strict=True)]+[prior/x/"receipts"/x for x in
    ("text_literal","string_concatenation","number_literal")]
expected=[("identifier_table",56256),("text_literal",24016),("string_concatenation",33504),("number_literal",35160)]
if char_gate:
    leaves=a.prior_leaves.resolve(strict=True)
    leaf_sizes=(("token_kind",30496),("arena",4520),("utf8",16112),("ud_suffix",27048),
        ("unicode_identifier",591296),("interchange_float",59584),("fundamental_type",6696))
    actual.extend(leaves/x/"receipts"/x for x,_ in leaf_sizes);expected.extend(leaf_sizes)
imports={};definitions=set()
for q,(owner,size) in zip(actual,expected):
    assert q.name==owner
    ob=load(q/"observation.json");raw=(q/"physical-symbols.txt").read_text()
    assert ob["attempted"]==1 and ob["rc"]==0 and ob["objectBytes"]==(q/"actual.obj").stat().st_size==size
    assert ob["argv"][0]==str(driver) and ob["linkActions"]==ob["targetActions"]==0 and not ob["strictClaim"]
    assert "--sysroot="+str(sdk/"sysroot") in ob["argv"]
    named=set(ob["namedPhysicalImports"])
    for sym in named:assert re.search(r"\bUND[ \t]+"+re.escape(sym)+r"[ \t]*$",raw,re.M)
    imports[q.name]=named
    definitions.update(re.findall(r"^\s*\d+:\s+\w+\s+\d+\s+(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+\w+\s+\d+\s+(\S+)\s*$",raw,re.M))
all_und=set.union(*imports.values())
assert (len(all_und),len(all_und&definitions))==((69,19) if char_gate else (60,3))
# Named current source demands, not maintenance or historical UND; map
# exact original definitions and verify real fresh strong ELF exports.
all_spec={
 "utf8":("support/unicode/utf8",3177,{"_Z10AppendUtf8RSsDi","_Z10DecodeUtf8PKhm"},set()),
 "ud_suffix":("lex/ud_suffix",1956,{"_Z19IsUserDefinedSuffixPKcjbb"},set()),
 "unicode_identifier":("support/unicode/identifier",9272,{"_ZN7unicode14NamedCharacterEPKcjRj"},set()),
 "interchange_float":("lex/interchange_float",18663,{"_Z20ScanInterchangeValuePKcjRK17InterchangeFormatRmS4_"},{"kBFloat16","kBinary128","kBinary16"}),
 "fundamental_type":("types/fundamental_type",5544,{"_Z22FloatingRepresentation15FundamentalTypeN12target_model6TargetE"},set()),
 "token_kind":("lex/token_kind",13685,{"_Z12FindCKeywordPKcj8CEditionbR9TokenKind","_Z15FindSimpleTokenPKcjR9TokenKind"},set()),
 "arena":("support/memory/arena",1590,{"_ZN5Arena13allocate_slowEmm","_ZN5Arena6rewindERKNS_4MarkE"},set()),
}
assert len(set.union(*(x[2]|x[3] for x in all_spec.values())))==13
if char_gate:
    char_demands={"_Z16IsAnnexE1Allowedi","_Z24IsC99IdentifierCharacterib","_Z28IsAnnexE2DisallowedInitiallyi"}
    assert char_demands<=imports["ud_suffix"]-definitions
    all_spec={"char_classes":("preprocess/lexer/char_classes",8123,char_demands,set())}
spec=[];rows={}
for name in a.owners:
    role,n,funcs,objects=all_spec[name]
    demand=funcs|objects
    assert demand<=all_und-definitions
    src=root/"dev/src"/(role+".cpp")
    assert src.is_file() and src.stat().st_size==n
    rows[role]={"source":str(src),"relative":str(src.relative_to(root)),"flags":[],
                "sourceBytes":n,"actualDemand":sorted(demand),
                "actualDemandOwners":{x:sorted(k for k,v in imports.items() if x in v) for x in sorted(demand)}}
    spec.append((name,role,n,funcs,objects))
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start_all=time.monotonic_ns()
summary={"scope":"ordinary-native-current-posttoken-leaf-owners",
         "currentDemandReceipts":[str(x) for x in actual],"historicalObjectsUsed":False,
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
