# SPDX-License-Identifier: Apache-2.0
"""Actual Native primary provider typed ABI records; never import or run negatives."""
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
    sources=Path(__file__).resolve().parent/"fixtures/native_module_provider"
    observed={}
    with tempfile.TemporaryDirectory(prefix="module-provider-",dir=evidence) as work:
        d=Path(work)
        base=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
        def run(name,command,expected=0,diagnostic=None):
            start=time.monotonic_ns()
            p=subprocess.run(list(map(str,command)),cwd=d,capture_output=True,timeout=60)
            elapsed=time.monotonic_ns()-start
            (evidence/(name+".stdout")).write_bytes(p.stdout)
            (evidence/(name+".stderr")).write_bytes(p.stderr)
            if diagnostic:
                assert 0<p.returncode<126 and diagnostic in p.stderr.decode(errors="replace"),(name,p.returncode,p.stderr,p.stdout)
            else:assert p.returncode==expected,(name,p.returncode,p.stderr,p.stdout)
            observed[name]={"rc":p.returncode,"elapsed_ns":elapsed}
            print(f"{name} PASS rc={p.returncode} elapsed_ns={elapsed}")
            return p
        def provider(name,diagnostic=None,line=None):
            source=d/(name+".cppm");source.write_bytes((sources/source.name).read_bytes())
            obj=d/(name+".o");bmi=d/(name+".bmi");facts=d/(name+".json");safety=d/(name+".jsonl")
            command_result=run(name,[*base,"--strict","-c",source,"--module-provider=lane.editor",
                      "--module-bmi="+str(bmi),"--module-facts="+str(facts),"--safety-report="+str(safety),"-o",obj],
                diagnostic=diagnostic)
            if diagnostic:
                assert not any(x.exists() for x in (obj,bmi,facts,safety)),name
                assert f"{source.name}:{line}:" in command_result.stderr.decode(errors="replace"),(name,command_result.stderr)
            else:
                assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and bmi.is_file() and facts.is_file()
                return obj,bmi,facts,safety
        obj,bmi,facts,safety=provider("valid")
        proof=json.loads(facts.read_text())
        assert proof["scope"]=="native-module-provider-v1" and proof["accepted"] and proof["validatedObject"] and proof["validatedBmi"]
        assert (proof["module"],proof["typedDeclarations"],proof["privateFunctions"],proof["exportedFunctions"])==("lane.editor",6,2,4),proof
        assert proof["objectBytes"]==obj.stat().st_size and proof["bmiBytes"]==bmi.stat().st_size
        assert proof["bmiReadRecords"]==proof["bmiWriteRecords"]==4,proof
        records={e["name"]:e for e in proof["exportRecords"]}
        expected={"module_answer":("i32",["i32"],3,23),
                  "module_flag":("bool",["bool"],5,17),
                  "module_count":("u32",["u32"],7,28),
                  "module_sink":("void",[],8,24)}
        assert set(records)==set(expected),records
        for name,(kind,params,line,col) in expected.items():
            actual=records[name]
            assert actual["symbol"]==name and actual["linkage"]=="C" and actual["noexcept"] is True
            assert actual["returnType"]==kind and actual["parameterTypes"]==params,actual
            assert Path(actual["file"]).name=="valid.cppm" and actual["line"]==line and actual["column"]==col,actual
        events=[json.loads(row) for row in safety.read_text().splitlines()]
        summary=next(e for e in events if e["kind"]=="summary")
        assert summary["accepted"] and summary["validatedABI"] and summary["validatedObject"] and summary["errors"]==0,summary
        observed["valid"]["providerProof"]=proof
        observed["valid"]["actualStrictSummary"]=summary
        read=run("read-actual-provider-bmi",[cxc,"module","inspect","--bmi",bmi,"--json"])
        actual=json.loads(read.stdout)
        assert actual["validatedBmi"] and actual["exportRecords"]==proof["exportRecords"] and actual["bmiBytes"]==proof["bmiBytes"],actual
        observed["read-actual-provider-bmi"]["readerProof"]=actual
        # Deliberately ordinary C-linkage declarations consume only the actual
        # native object. This is an ABI witness, not a module importer.
        consumer=d/"ordinary-consumer.cpp";consumer.write_bytes((sources/consumer.name).read_bytes())
        exe=d/"ordinary-consumer"
        run("ordinary-object-link",[*base,"--linker=cxclinker",consumer,obj,"-o",exe])
        run("ordinary-object-execute",[exe],expected=42)
        for name,diagnostic,line in (
            ("non-c-export","explicit C linkage",2),
            ("static-export","internal linkage",2),
            ("nonstatic-private","explicit internal static linkage",2),
            ("private-type","explicit static scalar function definition",2),
            ("pointer-signature","parameter exceeds fixed scalar ABI coverage",2),
            ("duplicate-name","duplicate Native module provider function name",3),
            ("inline-export","concrete noninline typed function body",2),
            ("default-argument","parameter exceeds fixed scalar ABI coverage",2),
            ("redeclaration","explicit C-linkage scalar function definition",2),
            ("unknown-arithmetic","[CX3008] signed integer range safety is unproved",3),
            ("uninitialized","CXN1003",4),
            ("unsupported-import","does not support imports",2),
            ("private-export","export requires module interface purview",4),
        ):
            provider(name,diagnostic,line)
    (evidence/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_MODULE_PROVIDER_CLI_PASS cases="+str(len(observed)))
if __name__=="__main__":
    main()
