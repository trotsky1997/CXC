#!/usr/bin/env python3
"""Actual Native provider route, scope, and all-output transaction boundaries."""
import argparse,json,subprocess,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--cxc",type=Path,required=True);a=p.parse_args()
cxc=a.cxc.resolve()
def invoke(args,expected=0,fragment=None):
    t=time.monotonic_ns()
    r=subprocess.run([str(x) for x in args],capture_output=True,text=True,timeout=90)
    print("actual rc",r.returncode,"elapsed_ns",time.monotonic_ns()-t)
    if r.stderr: print(r.stderr.strip())
    assert (r.returncode==expected if expected is not None else r.returncode!=0), (args,r.returncode,r.stdout,r.stderr)
    if fragment:assert fragment in r.stderr,(fragment,r.stderr)
    return r
with tempfile.TemporaryDirectory(prefix="cxc-s17-route-") as root:
    d=Path(root);source=d/"provider.cppm";obj=d/"provider.o";bmi=d/"provider.bmi";facts=d/"provider.json";safety=d/"safety.jsonl"
    native=[cxc,"--backend=native","--compile-device=cpu","-std=c++23","-nostdinc","-nostdinc++"]
    cap=json.loads(invoke([*native,"--version","--json"]).stdout)
    assert cap["moduleProviderScope"]=="native-module-provider-v1"
    original='export module direct.proof;\nstatic int helper(int x) noexcept {return x;}\nexport extern "C" int answer(int x) noexcept {return helper(x);}\n'
    source.write_text(original)
    base=[*native,"--strict","--module-provider=direct.proof","-c",source,"-o",obj,
          "--module-bmi="+str(bmi),"--module-facts="+str(facts),"--safety-report="+str(safety)]
    invoke(base)
    proof=json.loads(facts.read_text());read=json.loads(invoke([cxc,"module","inspect","--bmi",bmi,"--json"]).stdout)
    assert proof["validatedBmi"] and proof["validatedObject"] and read["validatedBmi"]
    assert proof["source"]==str(source) and proof["bmi"]==str(bmi) and proof["object"]==str(obj)
    assert proof["module"]==read["module"]=="direct.proof"
    assert proof["typedDeclarations"]==2 and proof["privateFunctions"]==1
    assert proof["exportRecords"]==read["exportRecords"] and [x["name"] for x in read["exportRecords"]]==["answer"]
    assert proof["objectBytes"]==obj.stat().st_size and proof["bmiBytes"]==bmi.stat().st_size
    events=[json.loads(x) for x in safety.read_text().splitlines()]
    assert events[-1]["accepted"] and events[-1]["validatedObject"] and events[-1]["objectBytes"]==obj.stat().st_size
    old=[p.read_bytes() for p in (obj,bmi,facts,safety)]
    for changed,fragment in [(original.replace("direct.proof","mismatch"),"native module provider name or primary interface does not match"),
        (original.replace("static int helper","import missing;\nstatic int helper"),"native module provider does not support imports (S18)")]:
        source.write_text(changed)
        invoke(base,None,fragment)
        assert [p.read_bytes() for p in (obj,bmi,facts,safety)]==old
    source.write_text(original)
    invoke([x if x!="--module-bmi="+str(bmi) else "--module-bmi="+str(obj) for x in base],None,"outputs must be distinct")
    assert [p.read_bytes() for p in (obj,bmi,facts,safety)]==old
    invoke([x if x!="--module-facts="+str(facts) else "--module-facts="+str(d/"absent/facts") for x in base],None,"staging directory")
    assert [p.read_bytes() for p in (obj,bmi,facts,safety)]==old
    invoke([x for x in base if x!="--strict" and not str(x).startswith("--safety-report=")],None,"native module provider requires")
    invoke([cxc,"module","inspect","--bmi",bmi],2,"usage:")
    # A conventional Native importer has not become supported accidentally.
    consumer=d/"consumer.cpp";consumer.write_text("import direct.proof;\nint main(){return 0;}\n")
    consumer_obj=d/"consumer.o"
    invoke([*native,"-c",consumer,"-o",consumer_obj],None)
    assert not consumer_obj.exists()
    print("S17_NATIVE_PROVIDER_ROUTE_PASS",proof)
