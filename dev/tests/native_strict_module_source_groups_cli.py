#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Actual package-owned support TU + module provider and importer combined.
import argparse,json,subprocess,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True);p.add_argument("--sysroot",type=Path,required=True)
p.add_argument("--receipts",type=Path,required=True)
a=p.parse_args();cxc=a.compiler.resolve();sdk=a.sysroot.resolve();out=a.receipts.resolve();out.mkdir(parents=True,exist_ok=True)
base=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk)]
with tempfile.TemporaryDirectory(prefix="strict-module-source-groups-") as tmp:
    root=Path(tmp).resolve();support=root/"helper.cpp";provider=root/"provider.cppm";main=root/"main.cpp";other=root/"other.cppm"
    sp='extern "C" int helper(int n) noexcept {if(n==7)return 42;return 17;}\n'
    pr='export module sample;\nextern "C" int helper(int) noexcept;\nexport extern "C" int public_api(int n) noexcept {return helper(n);}\n'
    im='import sample;\nint main(){int value=public_api(7);if(public_api(8)!=17)return 1;return value;}\n'
    support.write_text(sp);provider.write_text(pr);main.write_text(im)
    other.write_text('export module other;\nexport extern "C" int other_api(int n) noexcept {return n;}\n')
    manifest=root/"group.tsv";obj=root/"combined.obj";safe=root/"safety.jsonl";facts=root/"ownership.json";exe=root/"app";link=root/"link.json"
    hdr="cxc-native-strict-module-program/2\n"
    text=hdr+f"provider\tpkg\tsample\t{provider}\t-\nimporter\tapp\t{main}\tsample\nsupport\tpkg\t{support}\n"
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
        assert d["accepted"] and d["bodySafety"]=="proved-closed-source" and d["sources"]==list(map(str,[support,provider,main]))
        assert group["groupScope"]=="native-strict-module-source-groups-v1"
        assert group["supportUnits"]==group["supportBindings"]==group["supportCalls"]==1
        assert group["providerUnits"]==group["importerUnits"]==group["interfaceReads"]==group["interfaceRecords"]==group["typedBindings"]==1
        assert group["importedCalls"]==2 and work["crossUnitEdges"]==3
        su,pu,iu=group["units"]
        assert su["kind"]=="support" and su["package"]=="pkg" and su["supportFunctions"]==1 and su["interfaceRecords"]==0
        assert pu["kind"]=="provider" and pu["package"]=="pkg" and pu["supportBindings"]==pu["supportCalls"]==1
        assert iu["kind"]=="importer" and iu["package"]=="app" and iu["supportBindings"]==iu["supportCalls"]==0
        rows=[json.loads(x) for x in safe.read_text().splitlines()]
        assert rows[-1]["accepted"] and all(rows[-1][k] for k in ("validatedLowIR","validatedMachine","validatedABI","validatedObject"))
        assert obj.read_bytes()[:4]==b"\x7fELF" and obj.stat().st_size==d["objectBytes"]
        (out/(name+".ownership.json")).write_text(facts.read_text());(out/(name+".safety.jsonl")).write_text(safe.read_text())
    accepted("accepted")
    run("internal-link",base+[str(obj),"--linker=cxclinker","--emit-link-facts="+str(link),"-o",str(exe)],0)
    (out/"link.json").write_text(link.read_text());run("target",[str(exe)],42)
    saved={p:p.read_bytes() for p in (obj,facts)}
    for name,file,new,reason in (
      ("unknown-support",provider,pr.replace("helper","absent"),"no matching prior same-package definition"),
      ("wrong-signature",provider,pr.replace('int helper(int) noexcept','unsigned int helper(int) noexcept',1),"no matching prior same-package definition"),
      ("private-support",main,im.replace("public_api(7)","helper(7)",1),"undeclared function name"),
      ("unsafe-support",support,sp.replace("if(n==7)return 42;return 17;","int value;return value;",1),"CXN1003"),
      ("unused-prototype",provider,pr.replace("return helper(n);","return 42;",1),"unused support prototype"),
      ("unused-support",provider,pr.replace('extern "C" int helper(int) noexcept;\n',"").replace("return helper(n);","return 42;",1),
         "used support units disagree"),
    ):
        prev=file.read_text();file.write_text(new);run(name,argv,None,reason)
        assert all(p.read_bytes()==v for p,v in saved.items()),name
        file.write_text(prev)
    manifest.write_text(hdr+f"provider\tpkg\tsample\t{provider}\t-\nprovider\totherpkg\tother\t{other}\t-\nimporter\tapp\t{main}\tsample,other\nsupport\totherpkg\t{support}\n")
    main.write_text('import sample;\nimport other;\nint main(){if(other_api(17)!=17)return 1;return public_api(7);}\n')
    run("wrong-package",argv,None,"no matching prior same-package definition")
    assert all(p.read_bytes()==v for p,v in saved.items())
    main.write_text(im);manifest.write_text(text);accepted("restored")
    (out/"observations.json").write_text(json.dumps(results,indent=2))
    print("NATIVE_STRICT_MODULE_SOURCE_GROUPS_PASS actual="+str(len(results)))
