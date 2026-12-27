#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Current CP144 original inner compiler eight independently demanded sources, evidence-only ordinary scope."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","inner","historical-receipt","directory"):p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
def load(p):return json.loads(p.read_text())
inner=a.inner.resolve(strict=True);prior=load(inner/"observation.json")
assert prior["rc"]==0 and prior["argv"][0]==str(driver) and prior["objectBytes"]==(inner/"actual.obj").stat().st_size==1059480
assert prior["actualStrongRole"]=="_Z15cxc_native_mainiPPc" and not prior["typedFactsRequested"] and not prior["typedFactsVerified"]
raw=(inner/"physical-symbols.txt").read_text();actual=set(prior["namedPhysicalImports"])
# Exact physical CPPgm UND role identities, not hypothetical maintenance imports.
spec=[
 ("native_compile_facts","gpu_compile/native_compile_facts",3051,["_ZN3cxc11gpu_compile23same_compile_facts_pathERKSsS2_"]),
 ("lookup","sema/lookup",48483,["_ZN4sema10NameLookup7reserveEj"]),
 ("syntax_unit","syntax/syntax_unit",8356,["_ZN6syntax10SyntaxUnit21inspect_module_sourceERNS_20ModuleIntentDocumentEbb",
    "_ZN6syntax10SyntaxUnit5parseEv","_ZN6syntax10SyntaxUnitC1ERK19PreprocessorOptionsRKSsbP23NativeTuDependencyFactsPSiPKN6driver19NativeCpp2SourceMapE",
    "_ZNK6syntax10SyntaxUnit6locateERK13InternalError"]),
 ("aarch64_environment","driver/aarch64_environment",4571,["_ZN6driver19add_aarch64_headersER19PreprocessorOptionsRKSsS3_NS_16StandardIncludesE"]),
 ("wasm_environment","driver/wasm_environment",3319,["_ZN6driver16add_wasm_headersER19PreprocessorOptionsRKSsS3_NS_16StandardIncludesE"]),
 ("wasm_link_options","driver/wasm_link_options",890,["_ZN6driver22parse_wasm_link_optionERKSt6vectorISsSaISsEERmRN7backend15WasmLinkOptionsE"]),
 ("host_link","driver/host_link",3558,["_ZN6driver22parse_host_link_optionERKSt6vectorISsSaISsEERmmPNS_15HostLinkOptionsE"]),
 ("parser_state","syntax/parser_state",16648,["_ZNK6syntax11ParserState8countersEv"]),
]
history=load(a.historical_receipt)
for name,role,extent,demands in spec:
    rel="dev/src/"+role+".cpp";found=[x for x in history["sourceInventory"] if x["relative"]==rel]
    assert len(found)==1 and found[0]["flags"]==[] and (root/rel).stat().st_size==extent
    for sym in demands:assert sym in actual and re.search(r"\bUND[ \t]+"+re.escape(sym)+r"$",raw,re.M)
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
report={"scope":"ordinary-native-current-cppgm-small-source-owners","selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,
    "innerReceipt":str(inner),"actions":{},"typedFactsRequested":False,"typedFactsVerified":False,"strictClaim":False,"linkActions":0,"targetActions":0}
def save():(out/"observations.json").write_text(json.dumps(report,indent=2)+"\n")
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
    "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
for name,role,extent,demands in spec:
    folder=out/name;folder.mkdir();src=root/"dev/src"/(role+".cpp")
    obj=folder/"actual.obj";deps=folder/"dependencies.json";diag=folder/"diagnostics.json"
    argv=[*base,"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
    ob={"source":str(src),"sourceBytes":extent,"demandedPhysicalRoles":demands,"argv":argv,"attempted":1,
        "typedFactsRequested":False,"typedFactsVerified":False,"strictClaim":False,"linkActions":0,"targetActions":0}
    report["actions"][name]=ob
    def record():(folder/"observation.json").write_text(json.dumps(ob,indent=2)+"\n");save()
    record();trace=folder/"compile.trace";start=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(trace),*argv],
        cwd=folder,env=env,capture_output=True,timeout=120)
    ob.update(rc=q.returncode,elapsedNs=time.monotonic_ns()-start)
    (folder/"stdout").write_bytes(q.stdout);(folder/"stderr").write_bytes(q.stderr);record()
    tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[str(driver)] and "execveat(" not in tr and "connect(" not in tr
    if q.returncode:
        assert not obj.exists()
        if diag.exists():ob["actualDiagnostics"]=load(diag)
        ob["actualStderr"]=q.stderr.decode(errors="replace");record()
        if any(x in ob["actualStderr"] for x in ("driver identity mismatch","invalid sysroot","unknown option","unrecognized option")):break
        continue
    d,g=load(deps),load(diag)
    assert d["accepted"] and d["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
    assert d["objectBytes"]==obj.stat().st_size
    physical=set()
    for row in d["inputs"]:
        pp=Path(row["path"]);st=pp.stat();assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"]);physical.add(pp.resolve(strict=True))
    assert src in physical and all(x.is_relative_to(root) or x.is_relative_to(sdk/"sysroot") for x in physical)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (folder/"physical-symbols.txt").write_text(raw)
    for sym in demands:assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(sym)+r"$",raw,re.M),sym
    ob.update(objectBytes=obj.stat().st_size,actualStrongRoles=demands,namedPhysicalImports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
        dependencyWork={k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")});record()
print(json.dumps(report));raise SystemExit(0 if len(report["actions"])==8 and all(x["rc"]==0 and "actualStrongRoles" in x for x in report["actions"].values()) else 1)
