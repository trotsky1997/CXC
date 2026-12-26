#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Actual one-process Strict provider/importer compilation and internal link.
import argparse,json,subprocess,tempfile,time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--sysroot",type=Path,required=True)
p.add_argument("--receipts",type=Path,required=True)
a=p.parse_args();cxc=a.compiler.resolve();sdk=a.sysroot.resolve();out=a.receipts.resolve()
out.mkdir(parents=True,exist_ok=True)
base=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk)]
with tempfile.TemporaryDirectory(prefix="strict-module-program-") as tmp:
    root=Path(tmp).resolve(); provider=root/"provider.cppm"; importer=root/"main.cpp"
    source='export module sample;\nstatic int local(int n) noexcept { if(n==7)return 42;return 17; }\nexport extern "C" int selected(int n) noexcept { return local(n); }\n'
    main='import sample;\nint main(){int answer=selected(7);if(selected(8)!=17)return 1;return answer;}\n'
    provider.write_text(source);importer.write_text(main)
    manifest=root/"group.tsv";obj=root/"group.obj";safety=root/"safety.jsonl";facts=root/"ownership.json";exe=root/"target";link=root/"link.json"
    text="cxc-native-strict-module-program/1\nprovider\tsample\t"+str(provider)+"\nimporter\t"+str(importer)+"\tsample\n"
    manifest.write_text(text)
    argv=base+["--strict","--strict-module-program="+str(manifest),"-c","-o",str(obj),"--safety-report="+str(safety),"--ownership-facts="+str(facts)]
    observations=[]
    def run(name,cmd,expected):
        start=time.monotonic_ns(); r=subprocess.run(cmd,cwd=root,capture_output=True,text=True,timeout=60)
        obs={"name":name,"argv":cmd,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
        observations.append(obs);(out/(name+".stderr")).write_text(r.stderr);(out/(name+".stdout")).write_text(r.stdout)
        assert (r.returncode==expected if expected is not None else r.returncode!=0),(name,r)
        return r
    def verify(name):
        run(name,argv,0)
        d=json.loads(facts.read_text());rows=[json.loads(x) for x in safety.read_text().splitlines()]
        group=d["moduleProgram"];assert d["accepted"] and d["bodySafety"]=="proved-closed-source"
        assert group["providerUnits"]==group["importerUnits"]==group["typedBindings"]==1
        assert group["importedCalls"]==2 and d["work"]["crossUnitEdges"]==2
        assert rows[-1]["accepted"] and rows[-1]["validatedLowIR"] and rows[-1]["validatedMachine"] and rows[-1]["validatedABI"] and rows[-1]["validatedObject"]
        assert obj.stat().st_size==d["objectBytes"] and obj.read_bytes()[:4]==b"\x7fELF"
        (out/(name+".ownership.json")).write_text(facts.read_text());(out/(name+".safety.jsonl")).write_text(safety.read_text())
    verify("accepted")
    run("link",base+[str(obj),"--linker=cxclinker","--emit-link-facts="+str(link),"-o",str(exe)],0)
    run("execute",[str(exe)],42)
    saved={p:p.read_bytes() for p in (obj,facts)}
    importer.write_text(main.replace("selected(7)","local(7)",1))
    run("private-name",argv,None);assert all(p.read_bytes()==v for p,v in saved.items())
    importer.write_text(main.replace("import sample;","import missing;",1))
    run("unknown-module",argv,None);assert all(p.read_bytes()==v for p,v in saved.items())
    importer.write_text('import sample;\nextern "C" int unauthorized(int);\nint main(){return unauthorized(7);}\n')
    run("unknown-body",argv,None);assert all(p.read_bytes()==v for p,v in saved.items())
    importer.write_text(main)
    provider.write_text(source.replace("return local(n);","int uninitialized;return uninitialized;",1))
    run("unsafe-provider",argv,None);assert all(p.read_bytes()==v for p,v in saved.items())
    provider.write_text(source);manifest.write_text(text.replace("\tsample\n","\tunknown\n"))
    run("unknown-manifest",argv,None);assert all(p.read_bytes()==v for p,v in saved.items())
    manifest.write_text(text)
    run("external-bmi-refused",argv+["--module-import=sample="+str(provider)],None)
    assert all(p.read_bytes()==v for p,v in saved.items())
    second=root/"second.cppm";other=root/"other.cpp"
    second.write_text('export module second;\nexport extern "C" int second_value(int n) noexcept {return n;}\n')
    other.write_text('import second;\nint another(){return second_value(17);}\n')
    importer.write_text('import sample;\nextern "C" int second_value(int) noexcept;\nint main(){return second_value(7);}\n')
    manifest.write_text(text+"provider\tsecond\t"+str(second)+"\nimporter\t"+str(other)+"\tsecond\n")
    run("unimported-provider-body",argv,None);assert all(p.read_bytes()==v for p,v in saved.items())
    importer.write_text(main)
    manifest.write_text(text);verify("restored")
    (out/"observations.json").write_text(json.dumps(observations,indent=2))
    print("NATIVE_STRICT_MODULE_PROGRAM_PASS actual="+str(len(observations)))
