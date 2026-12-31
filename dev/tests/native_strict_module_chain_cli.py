#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Real selected provider chain, independent graph and actual combined proof.
import argparse,json,subprocess,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True);p.add_argument("--sysroot",type=Path,required=True)
p.add_argument("--receipts",type=Path,required=True)
a=p.parse_args(); cxc=a.compiler.resolve();sdk=a.sysroot.resolve();out=a.receipts.resolve()
out.mkdir(parents=True,exist_ok=True)
base=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk)]
with tempfile.TemporaryDirectory(prefix="strict-module-chain-") as tmp:
    root=Path(tmp).resolve();leaf=root/"leaf.cppm";bridge=root/"bridge.cppm";main=root/"main.cpp"
    leaf_text='export module leaf;\nstatic int leaf_private(int n) noexcept {if(n==7)return 19;return 17;}\nexport extern "C" int leaf_value(int n) noexcept {return leaf_private(n);}\n'
    bridge_text='export module bridge;\nimport leaf;\nexport extern "C" int bridge_value(int n) noexcept {return leaf_value(n);}\n'
    main_text='import bridge;\nint main(){if(bridge_value(7)!=19)return 1;if(bridge_value(8)!=17)return 2;return 42;}\n'
    leaf.write_text(leaf_text);bridge.write_text(bridge_text);main.write_text(main_text)
    manifest=root/"chain.tsv";obj=root/"combined.obj";safe=root/"safety.jsonl";facts=root/"ownership.json";exe=root/"app";link=root/"link.json"
    hdr="cxc-native-strict-module-program/1\n"
    text=hdr+f"provider\tbridge\t{bridge}\tleaf\nprovider\tleaf\t{leaf}\nimporter\t{main}\tbridge\n"
    manifest.write_text(text)
    argv=base+["--strict","--strict-module-program="+str(manifest),"-c","-o",str(obj),"--safety-report="+str(safe),"--ownership-facts="+str(facts)]
    results=[]
    def run(name,cmd,expected,reason=""):
        start=time.monotonic_ns();r=subprocess.run(cmd,cwd=root,capture_output=True,text=True,timeout=60)
        results.append({"name":name,"argv":cmd,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start})
        (out/(name+".stderr")).write_text(r.stderr);(out/(name+".stdout")).write_text(r.stdout)
        assert (r.returncode==expected if expected is not None else r.returncode!=0),(name,r)
        if reason:assert reason in r.stderr,(name,r.stderr)
        return r
    def accepted(name):
        run(name,argv,0);d=json.loads(facts.read_text());group=d["moduleProgram"];work=d["work"]
        assert d["accepted"] and d["bodySafety"]=="proved-closed-source" and d["sources"]==list(map(str,[leaf,bridge,main]))
        assert group["chainScope"]=="native-strict-module-chain-v1" and group["providerUnits"]==2 and group["importerUnits"]==1
        assert group["providerImportEdges"]==group["providerImportedCalls"]==1 and group["importedCalls"]==work["crossUnitEdges"]==3
        assert group["interfaceReads"]==group["interfaceRecords"]==group["typedBindings"]==group["interfaceReuses"]==2
        assert group["units"][0]["module"]=="leaf" and group["units"][0]["imports"]==[]
        assert group["units"][1]["module"]=="bridge" and group["units"][1]["imports"]==["leaf"]
        assert group["units"][1]["typedBindings"]==group["units"][1]["importedCalls"]==group["units"][1]["interfaceReuses"]==1
        rows=[json.loads(x) for x in safe.read_text().splitlines()]
        assert rows[-1]["accepted"] and all(rows[-1][k] for k in ("validatedLowIR","validatedMachine","validatedABI","validatedObject"))
        assert obj.read_bytes()[:4]==b"\x7fELF" and obj.stat().st_size==d["objectBytes"]
        (out/(name+".ownership.json")).write_text(facts.read_text());(out/(name+".safety.jsonl")).write_text(safe.read_text())
    accepted("accepted")
    run("internal-link",base+[str(obj),"--linker=cxclinker","--emit-link-facts="+str(link),"-o",str(exe)],0)
    (out/"link.json").write_text(link.read_text())
    run("target",[str(exe)],42);saved={p:p.read_bytes() for p in (obj,facts)}
    for name,file,new,reason in (
        ("cycle",manifest,text.replace(f"provider\tleaf\t{leaf}\n",f"provider\tleaf\t{leaf}\tbridge\n"),"cycle in selected Strict module provider graph"),
        ("missing-mapping",manifest,text.replace("\tleaf\n","\tunknown\n",1),"unknown Strict module program provider"),
        ("unknown-source-import",bridge,bridge_text.replace("import leaf;","import unknown;",1),"no explicit native module BMI mapping for unknown"),
        ("reexport",bridge,bridge_text.replace("import leaf;","export import leaf;",1),"Strict module provider chain supports only ordinary named import prefix declarations"),
        ("private-name",bridge,bridge_text.replace("return leaf_value(n);","return leaf_private(n);",1),"undeclared function name"),
        ("unimported-transitive",main,main_text.replace("bridge_value(7)","leaf_value(7)",1),"undeclared function name"),
        ("unsafe-leaf",leaf,leaf_text.replace("return leaf_private(n);","int value;return value;",1),"CXN1003"),
    ):
        previous=file.read_text();file.write_text(new)
        run(name,argv,None,reason)
        assert all(p.read_bytes()==b for p,b in saved.items()),name
        file.write_text(previous)
    accepted("restored")
    (out/"observations.json").write_text(json.dumps(results,indent=2))
    print("NATIVE_STRICT_MODULE_CHAIN_PASS actual="+str(len(results)))
