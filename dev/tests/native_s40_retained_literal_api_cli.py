#!/usr/bin/env python3
"""One ordinary Native consumer of eight retained original objects, or char-class-only."""
import argparse,collections,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--char-only",action="store_true")
a=p.parse_args()
driver=a.compiler.resolve(strict=True); sdk=driver.parent.parent; root=a.source_root.resolve(strict=True)
r=a.receipts.resolve(strict=True)
assert driver.parent.parent.name=="installed-g1-cp51-unexpected-observer-equal-arithmetic-runtime"
# Explicit retained original receipts, not newly compiled or substituted objects.
spec=[
 ("number",r/"number-literal-x87-selected-cp48/number_literal","lex/number_literal.cpp",21948,35112),
 ("text",r/"number-literal-x87-selected-cp48/text_literal","lex/text_literal.cpp",11558,23040),
 ("fundamental",r/"literal-original-providers-cp49/fundamental_type","types/fundamental_type.cpp",5544,6696),
 ("interchange",r/"literal-original-providers-shift-cp49/interchange_float","lex/interchange_float.cpp",18663,58624),
 ("utf8",r/"literal-original-providers-shift-cp49/utf8","support/unicode/utf8.cpp",3177,16112),
 ("suffix",r/"literal-original-providers-shift-cp49/ud_suffix","lex/ud_suffix.cpp",1956,26072),
 ("unicode",r/"unicode-identifier-selected-equal-cp51","support/unicode/identifier.cpp",9272,590312),
 ("char",r/"char-classes-cstddef-cp52","preprocess/lexer/char_classes.cpp",8123,6896)]
if a.char_only: spec=spec[-1:]
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
start=time.monotonic_ns()
def load(path): return json.loads(path.read_text())
def physical(obj,label,kind):
    with obj.open("rb") as f: header=f.read(64)
    assert header[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",header,16)==(kind,62)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (out/(label+"-symbols.txt")).write_text(raw)
    imports=set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))
    strong=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
    return imports,strong,raw
def identity(path,row):
    st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"]),(path,row)
def norm(path,producer_sdk):
    if path.is_relative_to(root/"dev/src"): return "source:"+str(path.relative_to(root/"dev/src"))
    if path.is_relative_to(producer_sdk/"sysroot"): return "sdk:"+str(path.relative_to(producer_sdk/"sysroot"))
    return None
# These are compiler-recorded extents and existing digests, compared only;
# no new hash tool or recomputation. Class-kind rows do not prove layout.
recorded=collections.defaultdict(dict)
providers={}; types={}; imports={}; strong={}
for name,d,source,nbytes,obytes in spec:
    assert d.is_dir()
    if name in ("number","text"):
        obs=next(x for x in load(d.parent/"observation.json")["actions"] if x["name"]==d.name)
    else: obs=load(d/"observation.json")
    assert obs.get("rc",obs.get("returnCode"))==0 and obs.get("attempted",1)==1
    assert obs["inventoryFlags"]==[] and obs["sourceBytes"]==nbytes
    assert obs["linkActions"]==obs["targetActions"]==0 and not obs["strictClaim"]
    src=root/"dev/src"/source
    assert Path(obs["source"])==src
    argv=obs["argv"]; old=Path(argv[0]).resolve(strict=True); oldsdk=old.parent.parent
    assert all(x in argv for x in ("--backend=native","--target=linux","--compile-device=cpu",
              "-std=c++23","--sysroot="+str(oldsdk/"sysroot"),"--sdk-component=freestanding-runtime",
              "-ffreestanding","-O0","-fno-strict-aliasing","-c",str(src)))
    obj=d/"actual.obj"; t=load(d/"typed.json"); dep=load(d/"dependencies.json"); g=load(d/"diagnostics.json")
    assert t["accepted"] and t["safety"]=="ordinary-native" and dep["accepted"] and dep["complete"]
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    assert obj.stat().st_size==dep["objectBytes"]==obytes
    assert Path(dep["source"])==src and Path(dep["object"])==obj
    for row in dep["inputs"]:
        path=Path(row["path"]);identity(path,row);key=norm(path.resolve(strict=True),oldsdk)
        assert key is not None,(name,path)
        recorded[key][name]=(row["bytes"],row["sha256"])
    im,sy,raw=physical(obj,name,1);imports[name]=im;strong[name]=sy;types[name]=t
    assert im==set(obs["namedPhysicalImports"]),(name,im,obs["namedPhysicalImports"])
    assert not (sy & set().union(*(v for k,v in strong.items() if k!=name))),name
    providers[name]={"object":str(obj),"objectBytes":obytes,"source":str(src),"sourceBytes":nbytes,
                     "compiler":str(old),"namedImports":sorted(im),"strongExports":sorted(sy),
                     "receipt":str(d)}
for path,rows in recorded.items():
    assert len(set(rows.values()))==1,(path,rows)
exports=set().union(*strong.values())
external=set().union(*imports.values())-exports
runtime={"memcpy","memcmp","memset","memchr","memmove","malloc","free","strlen","strtof","strtod","strtold",
         "__cppgm_eh_top","__cppgm_eh_dispatch","__cppgm_eh_catch","__cppgm_eh_payload",
         "__cppgm_eh_selector","__cxa_allocate_exception","__cxa_throw","__cxa_begin_catch",
         "__cxa_rethrow","__cxa_end_catch","_ZNSt11logic_errorC1EPKcm","_ZNSt11logic_errorD1Ev",
         "_ZNSt12length_errorC1EPKc","_ZTISt12length_error","_ZNSt12length_errorD1Ev","_ZTISt9bad_alloc",
         "_ZNSt9bad_allocD1Ev","_ZTVSt9bad_alloc","_ZNSt9exceptionD2Ev","_ZTVSt9exception"}
assert external==(set() if a.char_only else runtime),(external-runtime,runtime-external)
shared={k:sorted(rows) for k,rows in recorded.items() if len(rows)>1}
summary={"scope":"ordinary-native-retained-char-classes" if a.char_only else "ordinary-native-retained-literal-api",
         "strictClaim":False,"fullNativeStrictSelfBootstrapAccepted":False,"providerCompileReplayed":False,
         "providers":providers,"sharedRecordedInputs":shared,"pendingRuntimeSymbols":sorted(external),"actions":{}}
def save(): (out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"): env.pop(k,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
      "-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
def run(label,argv,rc):
    argv=list(map(os.fspath,argv)); trace=out/(label+".trace");t=time.monotonic_ns()
    result=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                           "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(result.stdout);(out/(label+".stderr")).write_bytes(result.stderr)
    summary["actions"][label]={"argv":argv,"rc":result.returncode,"elapsedNs":time.monotonic_ns()-t};save()
    assert result.returncode==rc,(label,result.returncode,result.stderr)
    raw=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    return result
fixture_root=root/"dev/tests/fixtures"
src=(fixture_root/"native_char_classes_original/main.cpp" if a.char_only else
     Path(__file__).resolve().parent/"fixtures/native_retained_literal_api/main.cpp").resolve(strict=True)
obj=out/"consumer.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("consumer",[*base,"-I"+str(fixture_root),"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
                "--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
t=load(typed);dep=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and dep["accepted"] and dep["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
assert obj.stat().st_size==dep["objectBytes"]
consumer_shared=set()
for row in dep["inputs"]:
    path=Path(row["path"]);identity(path,row);key=norm(path.resolve(strict=True),sdk)
    if key in recorded:
        assert (row["bytes"],row["sha256"])==next(iter(recorded[key].values())),(path,recorded[key])
        consumer_shared.add(key)
    else:
        assert key is not None or path.resolve(strict=True)==src or path.resolve(strict=True).is_relative_to(fixture_root)
assert "source:preprocess/lexer/char_classes.h" in consumer_shared
if not a.char_only:
    for h in ("lex/number_literal.h","lex/text_literal.h","lex/ud_suffix.h","lex/interchange_float.h",
              "support/unicode/identifier.h","support/unicode/utf8.h","types/fundamental_type.h"):
        assert "source:"+h in consumer_shared,h
im,sy,raw=physical(obj,"consumer",1)
assert not (sy & exports)
# Exact physical call targets plus typed signature shape on both ends.
def shape(g,tid):
    by_id={x["id"]:x for x in g["types"]}
    def rec(i):
        if i is None:return None
        x=by_id[i]
        return (x["kind"],x["fundamental"],x["cv"],rec(x["elementTypeId"]),
                tuple(rec(p) for p in x["parameterTypeIds"]))
    return rec(tid)
calls=[
 ("char","IsAnnexE1Allowed","_Z16IsAnnexE1Allowedi"),
 ("char","IsAnnexE2DisallowedInitially","_Z28IsAnnexE2DisallowedInitiallyi"),
 ("char","IsC99IdentifierCharacter","_Z24IsC99IdentifierCharacterib"),
 ("char","IsBasicSourceCharacter","_Z22IsBasicSourceCharacteri")]
if not a.char_only:
    calls += [
     ("number","ClassifyNumber","_Z14ClassifyNumberPKcj13NumberDialectN12target_model6TargetE"),
     ("number","ClassifyBitInt","_Z14ClassifyBitIntPKcjj13NumberDialect"),
     ("number","UserIntegerValue","_Z16UserIntegerValuePKcjRm"),
     ("number","ScanFloatingValue","_Z17ScanFloatingValuePKcj15FundamentalTypeRSsPhN12target_model6TargetE"),
     ("text","SplitTextLiteral","_Z16SplitTextLiteralPKcjR16TextLiteralParts"),
     ("text","TextLiteralPieceEnd","_Z19TextLiteralPieceEndPKcjj"),
     ("text","DecodeLiteralCharacter","_Z22DecodeLiteralCharacterPKcjRjR16LiteralCharacterbb"),
     ("text","EvaluateCharacterLiteral","_Z24EvaluateCharacterLiteralPKcj16CharacterDialectbhb"),
     ("text","CodeUnitWidth","_Z13CodeUnitWidth14EncodingPrefix"),
     ("text","StringElementType","_Z17StringElementType14EncodingPrefix"),
     ("fundamental","FundamentalTypeSize","_Z19FundamentalTypeSize15FundamentalTypeN12target_model6TargetE"),
     ("fundamental","FundamentalTypeSize","_Z19FundamentalTypeSize15FundamentalType"),
     ("fundamental","FloatingRepresentation","_Z22FloatingRepresentation15FundamentalTypeN12target_model6TargetE"),
     ("utf8","DecodeUtf8","_Z10DecodeUtf8PKhm"),("utf8","AppendUtf8","_Z10AppendUtf8RSsDi"),
     ("suffix","IsUserDefinedSuffix","_Z19IsUserDefinedSuffixPKcjbb"),
     ("unicode","NamedCharacter","_ZN7unicode14NamedCharacterEPKcjRj"),
     ("unicode","Properties","_ZN7unicode10PropertiesEDi"),
     ("unicode","append","_ZN7unicode8NfcCheck6appendEDiNS_19CharacterPropertiesE"),
     ("unicode","normalized","_ZNK7unicode8NfcCheck10normalizedEv")]
api={}
for role,name,symbol in calls:
    assert symbol in im and symbol in strong[role],(name,symbol)
    pt=types[role]
    available=[e for e in pt["entities"] if e["kind"]=="function" and e["name"]==name and e["defined"]]
    expected={shape(pt,e["typeId"]) for e in available}
    matches=[e for e in t["entities"] if e["kind"]=="function" and e["name"]==name and
             not e["defined"] and shape(t,e["typeId"]) in expected]
    sites=[x for x in t["expressions"] if x["directCall"] and x["entityId"] in {e["id"] for e in matches}]
    assert sites,(role,name,symbol,matches)
    api[symbol]={"provider":role,"typedDirectSites":len(sites),"typedEntities":[e["id"] for e in matches]}
summary["consumerSharedInputs"]=sorted(consumer_shared)
summary["api"]=api;summary["typedWork"]=t["work"]
summary["dependencyWork"]={k:dep[k] for k in ("probeAttempts","inputBytes","inputIdentities")}
summary["consumerBytes"]=obj.stat().st_size
save()
app=out/"witness.app"; link=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,
                     *(Path(v["object"]) for v in providers.values()),"-o",app],0)
proof=load(link)["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
assert proof["executableBytes"]==app.stat().st_size and proof["sdkRoot"]==str(sdk)
if not a.char_only:
    assert proof["sdkCstdlibMembersSelected"]>0 and proof["sdkMemoryMembersSelected"]>0
    assert proof["sdkStdexceptMembersSelected"]>0 and proof["sdkStdioMembersSelected"]>0
im_image,sy_image,raw_image=physical(app,"final-image",2)
assert not im_image
summary["linkProof"]=proof;summary["imageBytes"]=app.stat().st_size;save()
result=run("target",[app],42)
assert result.stdout==result.stderr==b""
summary["runtimeGroups"]={"charClassBoundaryGroups":9}
if not a.char_only: summary["runtimeGroups"].update({"unicodeUtf8BoundaryGroups":14,"numberTextGroups":16})
summary["elapsedNs"]=time.monotonic_ns()-start;save();print(json.dumps(summary))
