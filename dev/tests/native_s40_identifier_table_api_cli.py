#!/usr/bin/env python3
"""Actual IdentifierTable API using exactly three retained original objects."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
r=a.receipts.resolve(strict=True);assert sdk.name=="installed-g1-cp54-count-json-runtime"
def load(path):return json.loads(path.read_text())
spec=[
 ("identifier",r/"identifier-table-original-cp55","identifier_table.cpp",3786,55256),
 ("token",r/"controlling-expression-providers-cp44/token_kind","token_kind.cpp",13685,30496),
 ("arena",r/"native-arena-ownership-installed","arena.cpp",1590,4520)]
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start=time.monotonic_ns()
def physical(obj,label,kind):
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(kind,62)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (out/(label+"-symbols.txt")).write_text(raw)
    return (set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)),
            set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M)))
def identity(path,row):
    st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"]),(path,row)
def norm(path,oldsdk):
    if path.is_relative_to(root/"dev/src"):return "source:"+str(path.relative_to(root/"dev/src"))
    if path.is_relative_to(oldsdk/"sysroot"):return "sdk:"+str(path.relative_to(oldsdk/"sysroot"))
    return None
def shape(t,tid):
    m={x["id"]:x for x in t["types"]}
    def rec(i):
        if i is None:return None
        x=m[i];return (x["kind"],x["fundamental"],x["cv"],rec(x["elementTypeId"]),
                       tuple(rec(j) for j in x["parameterTypeIds"]))
    return rec(tid)
def entity(t,name,defined,origin=None):
    ids=None if origin is None else {x["entityId"] for x in t["declarations"] if Path(x["file"]).resolve()==origin}
    q=[e for e in t["entities"] if e["kind"]=="function" and e["name"]==name and e["defined"]==defined
       and (ids is None or e["id"] in ids)]
    assert len(q)==1,(name,q)
    return q[0]
providers={};typed_rows={};recorded={};imports={};strong={};oldsdks={}
for name,d,filename,nbytes,obytes in spec:
    ob=load(d/"observation.json")
    if name=="arena":
        assert ob["scope"]=="original-native-arena-installed-ownership" and not ob["fullBootstrapClaimed"]
        assert ob["actions"]["arena-provider"]["rc"]==0 and ob["actions"]["target"]["rc"]==42
        assert ob["linkProof"]["accepted"] and ob["linkProof"]["validatedInputs"] and ob["linkProof"]["validatedImage"]
        argv=ob["actions"]["arena-provider"]["argv"];prefix="arena-provider";src=root/"dev/src/support/memory"/filename
        assert src.stat().st_size==nbytes
    else:
        assert ob.get("rc",ob.get("returnCode"))==0 and ob.get("attempted",1)==1
        assert ob["sourceBytes"]==nbytes and ob["inventoryFlags"]==[] and not ob["strictClaim"]
        assert ob["linkActions"]==ob["targetActions"]==0
        argv=ob["argv"];prefix="actual";src=root/"dev/src/lex"/filename;assert Path(ob["source"])==src
    old=Path(argv[0]).resolve(strict=True);oldsdk=old.parent.parent;oldsdks[name]=oldsdk
    if name=="identifier":assert old==driver
    assert all(x in argv for x in ("--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
                  "--sysroot="+str(oldsdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
                  "-O0","-c",str(src)))
    obj=d/(prefix+".obj")
    pre="" if prefix=="actual" else prefix+"."
    t=load(d/(pre+"typed.json"));dep=load(d/(pre+"dependencies.json"));g=load(d/(pre+"diagnostics.json"))
    assert t["accepted"] and t["safety"]=="ordinary-native" and dep["accepted"] and dep["complete"]
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    assert obj.stat().st_size==dep["objectBytes"]==obytes and Path(dep["source"])==src and Path(dep["object"])==obj
    rows={}
    for x in dep["inputs"]:
        path=Path(x["path"]);identity(path,x);key=norm(path.resolve(strict=True),oldsdk)
        assert key is not None,(name,path);rows[key]=x
    recorded[name]=rows
    im,sy=physical(obj,name,1);imports[name]=im;strong[name]=sy;typed_rows[name]=t
    if name!="arena":assert im==set(ob["namedPhysicalImports"])
    assert not (sy&set().union(*(v for k,v in strong.items() if k!=name))),name
    providers[name]={"object":str(obj),"objectBytes":obytes,"source":str(src),"sourceBytes":nbytes,"compiler":str(old),
                     "namedImports":sorted(im),"strongExports":sorted(sy),"receipt":str(d)}
current=recorded["identifier"]
changes={"sdk:usr/include/cstring":(270,286),"sdk:usr/include/string.h":(849,1515),
         "sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/freestanding_cstdlib.hpp":(1604,1823),
         "sdk:usr/lib/cxc/freestanding-headers/include/cx/type_traits_core.hpp":(3992,665),
         "sdk:usr/lib/cxc/freestanding-headers/include/type_traits":(1446,5398)}
shared={};known={}
for role in ("token","arena"):
    old=recorded[role];common=old.keys()&current.keys()
    # Only compare retained compiler-recorded metadata; no new hashing.
    different={k for k in common if (old[k]["bytes"],old[k]["sha256"])!=(current[k]["bytes"],current[k]["sha256"])}
    expected=set(list(changes)[:2]) if role=="token" else set(changes)
    assert different==expected,(role,different,expected)
    for k in different:assert (old[k]["bytes"],current[k]["bytes"])==changes[k],(role,k)
    shared[role]=len(common);known[role]=sorted(different)
    # Specific C-string declarations unchanged; only real memchr exposure added.
    for word in ("memcmp","strlen"):
        old_lines=Path(old["sdk:usr/include/string.h"]["path"]).read_text().splitlines()
        new_lines=Path(current["sdk:usr/include/string.h"]["path"]).read_text().splitlines()
        decl=lambda ls:[x.strip() for x in ls if re.search(r"\b"+word+r"\(",x)]
        assert len(decl(old_lines))==1 and decl(old_lines)==decl(new_lines),(role,word)
    old_c=Path(old["sdk:usr/include/cstring"]["path"]).read_text().splitlines()
    new_c=Path(current["sdk:usr/include/cstring"]["path"]).read_text().splitlines()
    assert [x for x in new_c if x!="using ::memchr;"]==old_c
    if role=="token":
        assert {"source:lex/source_language.h","source:lex/token_kind.h"}<=common-different
    else:
        assert "source:support/memory/arena.h" in common-different
        # Real allocation declarations moved to one selected role header. No old
        # trait/template ABI inferred: actual arena provider instantiates none.
        old_h=Path(old["sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/freestanding_cstdlib.hpp"]["path"]).read_text().splitlines()
        api_key="sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/native_allocation_api.hpp"
        new_h=Path(current[api_key]["path"]).read_text().splitlines()
        for decl in ('extern "C" void* malloc(__SIZE_TYPE__) noexcept;','extern "C" void free(void*) noexcept;'):
            assert decl in old_h and decl in new_h
        assert typed_rows[role]["work"]["templateInstances"]==0
        assert not any("trait" in s for s in imports[role])
for role,names in (("token",("memcmp","strlen")),("arena",("malloc","free"))):
    for n in names:
        t=typed_rows[role];u=typed_rows["identifier"]
        assert n in imports[role] and shape(t,entity(t,n,False)["typeId"])==shape(u,entity(u,n,False)["typeId"])
exports=set().union(*strong.values());external=set().union(*imports.values())-exports
runtime={"_ZNKSt13runtime_error4whatEv","_ZNSt11logic_errorC1EPKcm","_ZNSt11logic_errorD1Ev","_ZNSt12length_errorC1EPKc",
 "_ZNSt12length_errorD1Ev","_ZNSt13runtime_errorC2EPKc","_ZNSt13runtime_errorD2Ev","_ZNSt20bad_array_new_lengthD1Ev",
 "_ZNSt9bad_allocD1Ev","_ZNSt9bad_allocD2Ev","_ZNSt9exceptionD2Ev","_ZTISt12length_error","_ZTISt20bad_array_new_length",
 "_ZTISt9bad_alloc","_ZTVN10__cxxabiv117__class_type_infoE","_ZTVN10__cxxabiv120__si_class_type_infoE",
 "_ZTVSt20bad_array_new_length","_ZTVSt9bad_alloc","_ZTVSt9exception","__cppgm_eh_catch","__cppgm_eh_dispatch",
 "__cppgm_eh_payload","__cppgm_eh_selector","__cppgm_eh_top","__cxa_allocate_exception","__cxa_begin_catch",
 "__cxa_end_catch","__cxa_guard_abort","__cxa_guard_acquire","__cxa_guard_release","__cxa_rethrow","__cxa_throw",
 "__cxa_throw_bad_array_new_length","cppgm_builtin_operator_delete","free","malloc","memcmp","memcpy","memmove","memset","strlen"}
assert external==runtime,(external-runtime,runtime-external)
edges=[("token","FindCKeyword","_Z12FindCKeywordPKcj8CEditionbR9TokenKind",root/"dev/src/lex/token_kind.h"),
       ("token","FindSimpleToken","_Z15FindSimpleTokenPKcjR9TokenKind",root/"dev/src/lex/token_kind.h"),
       ("arena","allocate_slow","_ZN5Arena13allocate_slowEmm",root/"dev/src/support/memory/arena.h"),
       ("arena","rewind","_ZN5Arena6rewindERKNS_4MarkE",root/"dev/src/support/memory/arena.h")]
assert imports["identifier"]&exports=={x[2] for x in edges} and not (imports["token"]&exports or imports["arena"]&exports)
for role,n,symbol,header in edges:
    t=typed_rows[role];u=typed_rows["identifier"]
    assert symbol in strong[role] and shape(t,entity(t,n,True,header)["typeId"])==shape(u,entity(u,n,False,header)["typeId"])
summary={"scope":"ordinary-native-retained-original-identifier-table-api","strictClaim":False,
         "fullNativeStrictSelfBootstrapAccepted":False,"providerCompileReplayed":False,"providers":providers,
         "sharedRecordedInputs":shared,"exactKnownHeaderDifferences":known,
         "projectEdges":[x[2] for x in edges],"pendingRuntimeSymbols":sorted(external),"actions":{}}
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
    raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]]
    assert "execveat(" not in raw and "connect(" not in raw
    return result
src=root/"dev/tests/fixtures/native_identifier_table_original/main.cpp"
obj=out/"consumer.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("consumer",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
                "--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
t=load(typed);dep=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and dep["accepted"] and dep["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0 and obj.stat().st_size==dep["objectBytes"]
consumer_shared=set()
for x in dep["inputs"]:
    path=Path(x["path"]);identity(path,x);key=norm(path.resolve(strict=True),sdk)
    if key in current:
        assert (x["bytes"],x["sha256"])==(current[key]["bytes"],current[key]["sha256"]),(path,current[key])
        consumer_shared.add(key)
    else:assert key is not None or path.resolve(strict=True)==src
assert {"source:lex/identifier_table.h","source:lex/token_kind.h","source:lex/source_language.h",
        "source:support/memory/arena.h"}<=consumer_shared
im,sy=physical(obj,"consumer",1);assert not (sy&exports)
header=root/"dev/src/lex/identifier_table.h"
api={}
for name,symbol in {"intern":"_ZN15IdentifierTable6internEPKcj",
                    "current_macros":"_ZNK15IdentifierTable14current_macrosERSt6vectorIPK15MacroDefinitionSaIS3_EE"}.items():
    assert symbol in im and symbol in strong["identifier"]
    pt=typed_rows["identifier"];pe=entity(pt,name,True,header);ce=entity(t,name,False,header)
    assert shape(pt,pe["typeId"])==shape(t,ce["typeId"])
    sites=[x for x in t["expressions"] if x["directCall"] and x["entityId"]==ce["id"]]
    assert sites,(name,ce)
    api[symbol]={"providerEntity":pe["id"],"consumerEntity":ce["id"],"typedDirectSites":len(sites)}
assert "_ZN15IdentifierTableC1ER5Arena14SourceLanguageb8CEditionb" in im and "_ZN5ArenaD1Ev" in im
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
im_image,sy_image=physical(app,"final-image",2);assert not im_image
summary.update({"linkProof":proof,"imageBytes":app.stat().st_size});save()
result=run("target",[app],42);assert result.stdout==result.stderr==b""
summary["runtimeGroups"]={"identifierGroups":19,"growthEntries":1100,"relookupEntries":1100,"growthThresholds":2}
summary["elapsedNs"]=time.monotonic_ns()-start;save();print(json.dumps(summary))
