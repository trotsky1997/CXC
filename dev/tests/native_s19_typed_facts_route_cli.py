#!/usr/bin/env python3
"""Real opt-in/opt-out typed facts, selected source relationships and safe outputs."""
import argparse,json,subprocess,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--cxc",type=Path,required=True);a=p.parse_args();cxc=a.cxc.resolve()
def run(args,expected=0,message=None):
    t=time.monotonic_ns();r=subprocess.run([str(x) for x in args],capture_output=True,text=True,timeout=120)
    print("actual rc",r.returncode,"elapsed_ns",time.monotonic_ns()-t)
    if r.stderr:print(r.stderr.strip())
    assert (r.returncode==expected if expected is not None else r.returncode!=0),(args,r.stdout,r.stderr)
    if message:assert message in r.stderr,(message,r.stderr)
    return r
with tempfile.TemporaryDirectory(prefix="cxc-s19-route-") as w:
    d=Path(w);source=d/"main.cpp";obj=d/"main.o";typed=d/"typed.json";diag=d/"diag.json";app=d/"app";noreport=d/"ordinary.o"
    source.write_text("int identity(int x) noexcept { return x; }\nint main(){ int value=identity(true); if(value==1)return 42;return 1; }\n")
    base=[cxc,"--backend=native","--compile-device=cpu","-std=c++23","-nostdinc","-nostdinc++","--stats"]
    cap=json.loads(run([*base,"--version","--json"]).stdout)
    assert cap["typedFactsScope"]=="native-typed-facts-v1" and cap["diagnosticFactsScope"]=="native-production-diagnostics-v1"
    old=run([*base,"-c",source,"-o",noreport])
    assert "requested=0 walk_nodes=0 type_requests=0" in old.stderr
    cmd=[*base,"-c",source,"-o",obj,"--typed-facts="+str(typed),"--diagnostic-facts="+str(diag)]
    r=run(cmd);assert "requested=1 walk_nodes=" in r.stderr
    facts=json.loads(typed.read_text());diagnostic=json.loads(diag.read_text())
    assert facts["accepted"] and diagnostic["accepted"] and diagnostic["diagnostics"]==[]
    assert facts["source"]==str(source) and facts["dependencies"]==[] and facts["imports"]==[]
    ts={x["id"]:x for x in facts["types"]};es={x["id"]:x for x in facts["entities"]}
    assert len(ts)==facts["work"]["typeRows"] and len(es)==facts["work"]["entityRows"]
    calls=[x for x in facts["expressions"] if x["directCall"]]
    assert len(calls)==1 and es[calls[0]["entityId"]]["name"]=="identity"
    assert any(x["conversion"] and ts[x["conversion"]["targetTypeId"]]["fundamental"]=="int"
               for x in facts["expressions"] if x["conversion"] and x["conversion"]["targetTypeId"])
    assert facts["lowering"]["functions"]==2 and facts["lowering"]["instructions"]>0
    run([cxc,"--backend=native","--compile-device=cpu","--linker=cxclinker",obj,"-o",app]);run([app],42)
    previous=[obj.read_bytes(),typed.read_bytes()]
    source.write_text("int main(){return missing_name;}\n")
    run(cmd,1,"undeclared")
    rejected=json.loads(diag.read_text())
    assert not rejected["accepted"] and rejected["diagnostics"] and rejected["diagnostics"][0]["stage"]=="semantic"
    assert rejected["diagnostics"][0]["location"]["line"]==1
    assert [obj.read_bytes(),typed.read_bytes()]==previous
    # Fresh negative has diagnostic-only output; prior good artifacts unrelated.
    fresh=d/"fresh.o";fresh_facts=d/"fresh.json"
    run([*base,"-c",source,"-o",fresh,"--typed-facts="+str(fresh_facts),"--diagnostic-facts="+str(diag)],1,"undeclared")
    assert not fresh.exists() and not fresh_facts.exists()
    template=d/"template.cpp";template_facts=d/"template.json";template_obj=d/"template.o"
    template.write_text("template<class T> T same(T x) { return x; }\nint main(){return same(42);}\n")
    run([*base,"-c",template,"-o",template_obj,"--typed-facts="+str(template_facts)])
    t=json.loads(template_facts.read_text())
    assert t["work"]["templateInstances"]==1
    instance=next(e for e in t["entities"] if e["instantiated"])
    primary=next(e for e in t["entities"] if e["id"]==instance["primaryEntityId"])
    assert instance["name"]==primary["name"]=="same" and instance["id"]!=primary["id"]
    assert any(e["directCall"] and e["entityId"]==instance["id"] for e in t["expressions"])
    print("S19_NATIVE_TYPED_FACTS_ROUTE_PASS",facts["work"],facts["lowering"],"real template work",t["work"])
