#!/usr/bin/env python3
"""Actual native import route, external body boundary, and output transaction."""
import argparse,json,subprocess,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--cxc",type=Path,required=True);a=p.parse_args()
cxc=a.cxc.resolve()
def invoke(args,expected=0,fragment=None):
    t=time.monotonic_ns()
    r=subprocess.run([str(x) for x in args],capture_output=True,text=True,timeout=90)
    print("actual rc",r.returncode,"elapsed_ns",time.monotonic_ns()-t)
    if r.stderr:print(r.stderr.strip())
    assert (r.returncode==expected if expected is not None else r.returncode!=0),(args,r.returncode,r.stdout,r.stderr)
    if fragment:assert fragment in r.stderr,(fragment,r.stderr)
    return r
with tempfile.TemporaryDirectory(prefix="cxc-s18-route-") as root:
    d=Path(root);src=d/"provider.cppm";provider=d/"provider.o";bmi=d/"provider.bmi";provider_facts=d/"provider.json"
    base=[cxc,"--backend=native","--compile-device=cpu","-std=c++23","-nostdinc","-nostdinc++"]
    cap=json.loads(invoke([*base,"--version","--json"]).stdout)
    assert cap["moduleImporterScope"]=="native-module-importer-v1" and cap["moduleProviderScope"]=="native-module-provider-v1"
    src.write_text('export module route.provider;\nstatic int hidden(int x) noexcept {return x;}\nexport extern "C" int answer(int x) noexcept {return hidden(x);}\n')
    invoke([*base,"--strict","--module-provider=route.provider","--module-bmi="+str(bmi),"--module-facts="+str(provider_facts),"-c",src,"-o",provider])
    source=d/"consumer.cpp";obj=d/"consumer.o";facts=d/"consumer.json";app=d/"app"
    original="import route.provider;\nimport route.provider;\nint main(){return answer(42);}\n"
    source.write_text(original)
    mapping="--module-import=route.provider="+str(bmi)
    cmd=[*base,mapping,"--module-import-facts="+str(facts),"-c",source,"-o",obj]
    invoke(cmd)
    proof=json.loads(facts.read_text())
    assert proof["bodySafety"]=="unproved" and proof["safety"]=="ordinary-native"
    assert proof["validatedBmis"] and proof["validatedObject"] and proof["objectBytes"]==obj.stat().st_size
    assert proof["importRequests"]==2 and proof["moduleReuses"]==1 and proof["modulesLoaded"]==1
    assert proof["bmiRecordsRead"]==proof["typedBindings"]==proof["importedFunctions"]==1
    assert proof["importedCalls"]==1 and proof["importedSymbols"]==["answer"]
    invoke([*base,"--linker=cxclinker",provider,obj,"-o",app])
    invoke([app],42)
    prior=[x.read_bytes() for x in (obj,facts,bmi)]
    invoke([*cmd,"--strict"],None,"native module importer cannot prove imported body safety in Strict mode")
    invoke([x for x in cmd if x!=mapping],None,"native module importer requires")
    invoke([*cmd,mapping],None,"duplicate native module BMI mapping")
    invoke([x if x!="--module-import-facts="+str(facts) else "--module-import-facts="+str(bmi) for x in cmd],None,"output aliases a BMI input")
    invoke([x if x!="--module-import-facts="+str(facts) else "--module-import-facts="+str(d/"missing/facts") for x in cmd],None,"staging directory")
    for changed,fragment in [(original.replace("import route.provider;","import unknown.provider;",1),"no explicit native module BMI mapping"),
                             (original.replace("answer(42)","hidden(42)"),"undeclared"),
                             ("import route.provider;\nint other(){return 0;}\n"+original,"only ordinary named import prefix")]:
        source.write_text(changed);invoke(cmd,None,fragment)
    assert [x.read_bytes() for x in (obj,facts,bmi)]==prior
    print("S18_NATIVE_IMPORTER_ROUTE_PASS",proof)
