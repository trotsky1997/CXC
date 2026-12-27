#!/usr/bin/env python3
"""Actual StringLiteralSequence API consumer with minimal six retained originals."""
import argparse,collections,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
r=a.receipts.resolve(strict=True)
assert sdk.name=="installed-g1-cp52-unexpected-access-enum-reaching-runtime"
def load(path):return json.loads(path.read_text())
prior=load(r/"retained-literal-api-cp52/observation.json")
assert not prior["strictClaim"] and not prior["providerCompileReplayed"]
assert prior["actions"]["target"]["rc"]==42 and prior["linkProof"]["accepted"]
assert len(prior["providers"])==8 and prior["runtimeGroups"]=={
    "charClassBoundaryGroups":9,"unicodeUtf8BoundaryGroups":14,"numberTextGroups":16}
spec=[
 ("text",r/"number-literal-x87-selected-cp48/text_literal","lex/text_literal.cpp",11558,23040),
 ("utf8",r/"literal-original-providers-shift-cp49/utf8","support/unicode/utf8.cpp",3177,16112),
 ("suffix",r/"literal-original-providers-shift-cp49/ud_suffix","lex/ud_suffix.cpp",1956,26072),
 ("unicode",r/"unicode-identifier-selected-equal-cp51","support/unicode/identifier.cpp",9272,590312),
 ("char",r/"char-classes-cstddef-cp52","preprocess/lexer/char_classes.cpp",8123,6896),
 ("concat",r/"string-concatenation-original-cp53","lex/string_concatenation.cpp",4277,32528)]
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start=time.monotonic_ns()
def physical(obj,label,kind):
    with obj.open("rb") as f:header=f.read(64)
    assert header[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",header,16)==(kind,62)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (out/(label+"-symbols.txt")).write_text(raw)
    im=set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))
    sy=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
    return im,sy,raw
def identity(path,row):
    st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"]),(path,row)
def norm(path,producer_sdk):
    if path.is_relative_to(root/"dev/src"):return "source:"+str(path.relative_to(root/"dev/src"))
    if path.is_relative_to(producer_sdk/"sysroot"):return "sdk:"+str(path.relative_to(producer_sdk/"sysroot"))
    return None
recorded=collections.defaultdict(dict);providers={};typed_rows={};imports={};strong={}
for name,d,source,nbytes,obytes in spec:
    assert d.is_dir()
    if name=="text":obs=next(x for x in load(d.parent/"observation.json")["actions"] if x["name"]==d.name)
    else:obs=load(d/"observation.json")
    assert obs.get("rc",obs.get("returnCode"))==0 and obs.get("attempted",1)==1
    assert obs["inventoryFlags"]==[] and obs["sourceBytes"]==nbytes
    assert obs["linkActions"]==obs["targetActions"]==0 and not obs["strictClaim"]
    src=root/"dev/src"/source
    assert Path(obs["source"])==src
    argv=obs["argv"];old=Path(argv[0]).resolve(strict=True);oldsdk=old.parent.parent
    if name=="concat":assert old==driver
    else:
        previous=prior["providers"][name]
        assert previous["receipt"]==str(d) and previous["objectBytes"]==obytes and previous["compiler"]==str(old)
    assert all(x in argv for x in ("--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
                  "--sysroot="+str(oldsdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
                  "-O0","-fno-strict-aliasing","-c",str(src)))
    obj=d/"actual.obj";t=load(d/"typed.json");dep=load(d/"dependencies.json");g=load(d/"diagnostics.json")
    assert t["accepted"] and t["safety"]=="ordinary-native" and dep["accepted"] and dep["complete"]
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    assert obj.stat().st_size==dep["objectBytes"]==obytes and Path(dep["source"])==src and Path(dep["object"])==obj
    for x in dep["inputs"]:
        path=Path(x["path"]);identity(path,x);key=norm(path.resolve(strict=True),oldsdk)
        assert key is not None,(name,path)
        # Compare retained recorded metadata only; no new source digest calculation.
        recorded[key][name]=(x["bytes"],x["sha256"])
    im,sy,raw=physical(obj,name,1);imports[name]=im;strong[name]=sy;typed_rows[name]=t
    assert im==set(obs["namedPhysicalImports"]),(name,im,obs["namedPhysicalImports"])
    assert not (sy&set().union(*(v for k,v in strong.items() if k!=name))),name
    providers[name]={"object":str(obj),"objectBytes":obytes,"source":str(src),"sourceBytes":nbytes,"compiler":str(old),
                     "namedImports":sorted(im),"strongExports":sorted(sy),"receipt":str(d)}
for path,rows in recorded.items():assert len(set(rows.values()))==1,(path,rows)
exports=set().union(*strong.values())
external=set().union(*imports.values())-exports
runtime={"memcpy","memcmp","memset","memchr","memmove","malloc","free","strlen","__cppgm_eh_top",
         "__cppgm_eh_dispatch","__cppgm_eh_catch","__cppgm_eh_payload","__cppgm_eh_selector",
         "__cxa_allocate_exception","__cxa_throw","__cxa_begin_catch","__cxa_rethrow","__cxa_end_catch",
         "_ZNSt11logic_errorC1EPKcm","_ZNSt11logic_errorD1Ev","_ZNSt12length_errorC1EPKc",
         "_ZTISt12length_error","_ZNSt12length_errorD1Ev","_ZTISt9bad_alloc","_ZNSt9bad_allocD1Ev",
         "_ZTVSt9bad_alloc","_ZNSt9exceptionD2Ev","_ZTVSt9exception"}
assert external==runtime,(external-runtime,runtime-external)
actual_edges={k:sorted(imports[k]&exports) for k in providers}
assert set(actual_edges["concat"])=={
    "_Z13CodeUnitWidth14EncodingPrefix","_Z16SplitTextLiteralPKcjR16TextLiteralParts",
    "_Z19IsUserDefinedSuffixPKcjbb","_Z10DecodeUtf8PKhm",
    "_Z22DecodeLiteralCharacterPKcjRjR16LiteralCharacterbb","_Z10AppendUtf8RSsDi"}
summary={"scope":"ordinary-native-retained-original-string-concatenation-api","strictClaim":False,
         "fullNativeStrictSelfBootstrapAccepted":False,"providerCompileReplayed":False,"providers":providers,
         "sharedRecordedInputs":{k:sorted(v) for k,v in recorded.items() if len(v)>1},
         "projectEdges":actual_edges,"pendingRuntimeSymbols":sorted(external),"actions":{}}
def save():(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src")]
def run(label,argv,rc):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");t=time.monotonic_ns()
    result=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                           "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(result.stdout);(out/(label+".stderr")).write_bytes(result.stderr)
    summary["actions"][label]={"argv":argv,"rc":result.returncode,"elapsedNs":time.monotonic_ns()-t};save()
    assert result.returncode==rc,(label,result.returncode,result.stderr)
    raw=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    return result
src=root/"dev/tests/fixtures/native_string_concatenation_original/main.cpp"
obj=out/"consumer.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("consumer",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
                "--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
t=load(typed);dep=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and dep["accepted"] and dep["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0 and obj.stat().st_size==dep["objectBytes"]
consumer_shared=set()
for x in dep["inputs"]:
    path=Path(x["path"]);identity(path,x);key=norm(path.resolve(strict=True),sdk)
    if key in recorded:
        assert (x["bytes"],x["sha256"])==next(iter(recorded[key].values())),(path,recorded[key])
        consumer_shared.add(key)
    else:assert key is not None or path.resolve(strict=True)==src
assert {"source:lex/string_concatenation.h","source:lex/text_literal.h","source:lex/token_spelling.h",
        "source:types/fundamental_type.h"}<=consumer_shared
im,sy,raw=physical(obj,"consumer",1);assert not (sy&exports)
def shape(g,tid):
    index={x["id"]:x for x in g["types"]}
    def rec(i):
        if i is None:return None
        x=index[i];return (x["kind"],x["fundamental"],x["cv"],rec(x["elementTypeId"]),
                           tuple(rec(j) for j in x["parameterTypeIds"]))
    return rec(tid)
header=root/"dev/src/lex/string_concatenation.h"
def entities(g,name,definition,origin):
    ids={x["entityId"] for x in g["declarations"] if Path(x["file"]).resolve()==origin}
    return [e for e in g["entities"] if e["kind"]=="function" and e["name"]==name and
            e["defined"]==definition and e["id"] in ids]
api={}
for name,symbol in {"clear":"_ZN21StringLiteralSequence5clearEv","add":"_ZN21StringLiteralSequence3addEPKcj",
                    "concatenate":"_ZN21StringLiteralSequence11concatenateEv"}.items():
    assert symbol in im and symbol in strong["concat"],symbol
    pt=typed_rows["concat"];expected=entities(pt,name,True,header)
    found=entities(t,name,False,header)
    assert len(expected)==len(found)==1 and shape(pt,expected[0]["typeId"])==shape(t,found[0]["typeId"]),name
    sites=[x for x in t["expressions"] if x["directCall"] and x["entityId"]==found[0]["id"]]
    assert sites,(name,found)
    api[symbol]={"providerEntity":expected[0]["id"],"consumerEntity":found[0]["id"],"typedDirectSites":len(sites)}
assert "_Z17StringElementType14EncodingPrefix" in im and "_Z17StringElementType14EncodingPrefix" in strong["text"]
summary.update({"api":api,"consumerSharedInputs":sorted(consumer_shared),"typedWork":t["work"],
                "dependencyWork":{k:dep[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
                "consumerBytes":obj.stat().st_size})
save()
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,
                     *(Path(v["object"]) for v in providers.values()),"-o",app],0)
proof=load(link)["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
assert proof["executableBytes"]==app.stat().st_size and proof["sdkRoot"]==str(sdk)
assert all(proof[k]>0 for k in ("sdkCstdlibMembersSelected","sdkMemoryMembersSelected",
                                "sdkStdexceptMembersSelected","sdkStdioMembersSelected"))
im_image,sy_image,raw_image=physical(app,"final-image",2);assert not im_image
summary.update({"linkProof":proof,"imageBytes":app.stat().st_size});save()
result=run("target",[app],42);assert result.stdout==result.stderr==b""
summary["runtimeGroups"]={"sequenceGroups":19,"reuseRounds":3,"piecesPerRound":32}
summary["elapsedNs"]=time.monotonic_ns()-start;save();print(json.dumps(summary))
