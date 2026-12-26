# SPDX-License-Identifier: Apache-2.0
"""Actual Native importer bindings and calls, never execute rejected inputs."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    a=p.parse_args()
    cxc=a.compiler.resolve(strict=True)
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    fixtures=Path(__file__).resolve().parent/"fixtures"
    sources=fixtures/"native_module_import"
    observed={}
    with tempfile.TemporaryDirectory(prefix="module-import-",dir=evidence) as work:
        d=Path(work)
        base=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
        def run(name,command,expected=0,reject=False):
            start=time.monotonic_ns()
            q=subprocess.run(list(map(str,command)),cwd=d,capture_output=True,timeout=60)
            elapsed=time.monotonic_ns()-start
            (evidence/(name+".stdout")).write_bytes(q.stdout)
            (evidence/(name+".stderr")).write_bytes(q.stderr)
            if reject:assert 0<q.returncode<126,(name,q.returncode,q.stderr,q.stdout)
            else:assert q.returncode==expected,(name,q.returncode,q.stderr,q.stdout)
            observed[name]={"rc":q.returncode,"elapsed_ns":elapsed}
            print(f"{name} PASS rc={q.returncode} elapsed_ns={elapsed}")
            return q
        provider=d/"valid.cppm";provider.write_bytes((fixtures/"native_module_provider"/"valid.cppm").read_bytes())
        obj=d/"provider.o";bmi=d/"provider.bmi";facts=d/"provider.json"
        run("provider-actual",[*base,"--strict","-c",provider,"--module-provider=lane.editor",
             "--module-bmi="+str(bmi),"--module-facts="+str(facts),"-o",obj])
        provider_report=json.loads(facts.read_text())
        assert provider_report["validatedBmi"] and provider_report["validatedObject"] and provider_report["exportedFunctions"]==4
        observed["provider-actual"]["proof"]=provider_report
        def compile_importer(name,negative=False,strict=False,lines=(),without_mapping=False):
            source=d/(name+".cpp");source.write_bytes((sources/source.name).read_bytes())
            out=d/(name+".o");report=d/(name+".json");safety=d/(name+".jsonl")
            args=[*base,"-c",source,"--module-import-facts="+str(report),"-o",out]
            if not without_mapping:args+=["--module-import=lane.editor="+str(bmi)]
            if strict:args+=["--strict","--safety-report="+str(safety)]
            q=run(name+("-strict" if strict else ""),args,reject=negative)
            if negative:
                assert not any(v.exists() for v in (out,report,safety)),name
                msg=q.stderr.decode(errors="replace")
                if strict:assert "cannot prove imported body safety in Strict mode" in msg,msg
                else:
                    assert any(f"{source.name}:{line}:" in msg for line in lines),(name,msg)
                    assert "ERROR" in msg or "error" in msg,(name,msg)
                    if name=="late-import":
                        assert "unsupported or invalid module inspection syntax" in msg,msg
                    if name=="late-import-prefix":
                        assert "supports only ordinary named import prefix declarations" in msg,msg
                return None
            assert out.read_bytes()[:6]==b"\x7fELF\x02\x01" and report.is_file()
            proof=json.loads(report.read_text())
            assert proof["schema"]=="cxc.native-module-importer.v1" and proof["scope"]=="native-module-importer-v1",proof
            assert proof["accepted"] and proof["validatedBmis"] and proof["validatedObject"] and proof["typedBindings"]==4,proof
            assert proof["safety"]=="ordinary-native" and proof["bodySafety"]=="unproved",proof
            assert proof["objectBytes"]==out.stat().st_size and proof["importRequests"]==proof["modulesLoaded"]==1,proof
            assert proof["typedSignatureChecks"]==7 and proof["visibleBindingChecks"]==4,proof
            assert proof["importedCalls"]==(4 if name=="valid" else 0),proof
            assert proof["importedSymbols"]==(["module_sink","module_flag","module_count","module_answer"] if name=="valid" else []),proof
            observed[name]["proof"]=proof
            return out
        actual=compile_importer("valid")
        assert actual
        exe=d/"actual"
        run("internal-import-link",[*base,"--linker=cxclinker",actual,obj,"-o",exe])
        run("internal-import-run", [exe],expected=42)
        shadow=compile_importer("local-shadow")
        assert shadow
        shadow_exe=d/"shadow"
        run("local-shadow-link",[*base,"--linker=cxclinker",shadow,"-o",shadow_exe])
        run("local-shadow-run",[shadow_exe],expected=42)
        # Strict BMI signature and prior provider proof are NOT a proof of
        # arbitrary importer body safety or selected external machine code.
        (d/"valid.o").unlink();(d/"valid.json").unlink()
        compile_importer("valid",negative=True,strict=True)
        for name,lines in (("private-name",(2,)),("private-helper",(2,)),("wrong-arity",(2,)),
                           ("wrong-argument",(2,)),("redeclare",(1,2)),("redefine",(1,2)),
                           ("overload",(1,2)),("address",(3,)),("late-import",(1,)),("late-import-prefix",(3,))):
            compile_importer(name,negative=True,lines=lines)
    (evidence/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_MODULE_IMPORT_CLI_PASS cases="+str(len(observed)))
if __name__=="__main__":
    main()
