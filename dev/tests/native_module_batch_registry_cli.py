#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real typed providers, shared decoded BMI bindings and actual batch refusal."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",required=True,type=Path)
    parser.add_argument("--directory",required=True,type=Path)
    parser.add_argument("--sysroot",type=Path)
    args=parser.parse_args()
    cxc=args.compiler.resolve(strict=True)
    evidence=args.directory.resolve()
    evidence.mkdir(parents=True,exist_ok=True)
    base=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
    if args.sysroot:base+=["--sysroot="+str(args.sysroot.resolve(strict=True))]
    observed={}
    with tempfile.TemporaryDirectory(prefix="native-module-batch-registry-",dir=evidence) as temp:
        root=Path(temp).resolve()
        source=root/"src";source.mkdir()
        alpha=source/"alpha.cppm";beta=source/"beta.cppm"
        aux=source/"aux.cpp";app=source/"main.cpp"
        alpha_good='export module scope.alpha;\nstatic int alpha_hidden(int value) noexcept {return value;}\nexport extern "C" int alpha_value(int value) noexcept {return alpha_hidden(value);}\n'
        beta_good='export module scope.beta;\nexport extern "C" int beta_value(int value) noexcept {return value;}\n'
        aux_good='import scope.alpha;\nimport scope.alpha;\nextern "C" int aux(){return alpha_value(17);}\n'
        app_good='import scope.alpha;\nimport scope.beta;\nextern "C" int aux();\nint main(){return alpha_value(19)+beta_value(6)+aux();}\n'
        alpha.write_text(alpha_good);beta.write_text(beta_good);aux.write_text(aux_good);app.write_text(app_good)
        def invoke(label,argv,expected=0,reject=False):
            start=time.monotonic_ns()
            p=subprocess.run(list(map(str,argv)),cwd=root,capture_output=True,timeout=120)
            observed[label]={"rc":p.returncode,"elapsed_ns":time.monotonic_ns()-start}
            (evidence/(label+".stdout")).write_bytes(p.stdout)
            (evidence/(label+".stderr")).write_bytes(p.stderr)
            if reject:assert 0<p.returncode<126,(label,p.stdout,p.stderr)
            else:assert p.returncode==expected,(label,p.returncode,p.stdout,p.stderr)
            return p
        def setup(label):
            out=root/label;out.mkdir()
            files={n:out/n for n in ("alpha.o","alpha.bmi","alpha.json","alpha.safety.jsonl",
                                    "beta.o","beta.bmi","beta.json","beta.safety.jsonl",
                                    "aux.o","aux.json","main.o","main.json","batch.json")}
            manifest=root/(label+".tsv")
            def row(*items):return "\t".join(map(str,items))
            manifest.write_text("\n".join([
                "cxc-native-module-batch/1",
                row("provider","scope.alpha",alpha,files["alpha.o"],files["alpha.bmi"],files["alpha.json"],files["alpha.safety.jsonl"]),
                row("importer",aux,files["aux.o"],files["aux.json"],"scope.alpha"),
                row("provider","scope.beta",beta,files["beta.o"],files["beta.bmi"],files["beta.json"],files["beta.safety.jsonl"]),
                row("importer",app,files["main.o"],files["main.json"],"scope.alpha,scope.beta")
            ])+"\n")
            return manifest,files
        def command(manifest,files):
            return [*base,"-c","--module-batch="+str(manifest),"--module-batch-facts="+str(files["batch.json"])]
        def positive(label):
            manifest,files=setup(label)
            invoke(label,command(manifest,files))
            for name in ("alpha","beta"):
                proof=json.loads(files[name+".json"].read_text())
                assert proof["validatedBmi"] and proof["validatedObject"] and proof["module"]=="scope."+name,proof
                assert proof["exportedFunctions"]==1 and proof["exportRecords"][0]["name"]==name+"_value",proof
                assert proof["exportRecords"][0]["parameterTypes"]==["i32"] and proof["exportRecords"][0]["returnType"]=="i32",proof
                assert proof["privateFunctions"]==(1 if name=="alpha" else 0),proof
                assert files[name+".bmi"].is_file() and files[name+".safety.jsonl"].is_file()
            for name,modules,requests,calls in (("aux",1,2,1),("main",2,2,2)):
                proof=json.loads(files[name+".json"].read_text())
                assert proof["accepted"] and proof["validatedBmis"] and proof["validatedObject"],proof
                assert proof["safety"]=="ordinary-native" and proof["bodySafety"]=="unproved",proof
                assert proof["importRequests"]==requests and proof["modulesLoaded"]==modules and proof["moduleReuses"]==requests-modules,proof
                assert proof["typedBindings"]==proof["bmiRecordsBound"]==modules and proof["importedCalls"]==calls,proof
                assert proof["bmiReads"]==proof["bmiBytesRead"]==proof["bmiRecordsRead"]==0 and proof["batchBmiReuses"]==modules,proof
                assert set(proof["importedSymbols"])==({"alpha_value"} if name=="aux" else {"alpha_value","beta_value"}),proof
                assert "alpha_hidden" not in proof["importedSymbols"],proof
                observed[label][name+"_proof"]=proof
            objects=[files[n+".o"] for n in ("alpha","beta","aux","main")]
            assert len(set(objects))==4 and all(f.read_bytes()[:6]==b"\x7fELF\x02\x01" for f in objects)
            aggregate=json.loads(files["batch.json"].read_text())
            assert aggregate["accepted"] and aggregate["validatedObjects"] and aggregate["validatedBmis"],aggregate
            assert aggregate["providerUnits"]==aggregate["importerUnits"]==2 and aggregate["unitsCompiled"]==4,aggregate
            assert aggregate["bmiWrites"]==aggregate["bmiReads"]==2,aggregate
            assert aggregate["bmiWriteRecords"]==aggregate["bmiReadRecords"]==2,aggregate
            assert aggregate["bmiBytesWritten"]==aggregate["bmiBytesRead"]==sum(files[n+".bmi"].stat().st_size for n in ("alpha","beta")),aggregate
            assert aggregate["bmiReuses"]==3 and aggregate["importRequests"]==4 and aggregate["moduleReuses"]==1,aggregate
            assert aggregate["typedBindings"]==aggregate["importedCalls"]==3 and aggregate["objectBytes"]==sum(f.stat().st_size for f in objects),aggregate
            times=[unit["elapsedNs"] for unit in aggregate["units"]]
            assert len(times)==4 and all(type(ns) is int and ns>=0 for ns in times),times
            assert type(aggregate["elapsedNs"]) is int and aggregate["elapsedNs"]>=sum(times),aggregate
            observed[label]["aggregate"]=aggregate
            executable=root/(label+"-app")
            invoke(label+"-internal-link",[*base,"--linker=cxclinker",*objects,"-o",executable])
            invoke(label+"-real-run",[executable],expected=42)
            return files
        good=positive("first-batch")
        previous={name:file.read_bytes() for name,file in good.items()}
        # Reusing the actual same destination set is a real transaction
        # test, not a fresh negative which merely leaves unrelated files.
        aux.write_text('import scope.alpha;\nextern "C" int aux(){return alpha_hidden(17);}\n')
        try:
            result=invoke("same-destination-private-refusal",command(root/"first-batch.tsv",good),reject=True)
            assert "undeclared" in result.stderr.decode(errors="replace").lower(),result.stderr
            assert all(file.read_bytes()==previous[name] for name,file in good.items())
        finally:aux.write_text(aux_good)
        def refusal(label,modified,replacement,restore,fragment,source_line=None):
            modified.write_text(replacement)
            try:
                manifest,files=setup(label)
                result=invoke(label,command(manifest,files),reject=True)
                message=result.stderr.decode(errors="replace")
                assert fragment.lower() in message.lower(),(label,message)
                if source_line:assert f"{modified.name}:{source_line}:" in message,(label,message)
                assert not any(p.exists() for p in files.values()),(label,list(files))
                assert all(p.read_bytes()==previous[n] for n,p in good.items()),label
            finally:modified.write_text(restore)
        refusal("duplicate-c-export",beta,'export module scope.beta;\nexport extern "C" int alpha_value(int value) noexcept {return value;}\n',beta_good,
                "duplicate native module batch exported C symbol")
        refusal("private-provider-name",aux,'import scope.alpha;\nextern "C" int aux(){return alpha_hidden(17);}\n',aux_good,
                "undeclared",2)
        refusal("wrong-import-signature",app,'import scope.alpha;\nimport scope.beta;\nint main(){return beta_value("not an integer");}\n',app_good,
                "error",3)
        refusal("unsupported-provider-import",beta,'export module scope.beta;\nimport scope.alpha;\nexport extern "C" int beta_value(int value) noexcept {return value;}\n',beta_good,
                "import")
        positive("recovered-batch")
        assert all(file.read_bytes()==previous[name] for name,file in good.items())
    (evidence/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_MODULE_BATCH_REGISTRY_CLI_PASS cases="+str(len(observed)))
if __name__=="__main__":main()
