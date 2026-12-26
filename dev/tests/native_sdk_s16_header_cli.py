# SPDX-License-Identifier: Apache-2.0
"""Actual Native installed-header include and Strict admission boundary."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--sdk",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    a=p.parse_args()
    sdk=a.sdk.resolve(strict=True)
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    driver=sdk/"bin/cxc"
    fixture=Path(__file__).resolve().parent/"fixtures"
    report=[]
    with tempfile.TemporaryDirectory(prefix="native-sdk-s16-headers-",dir=evidence) as tmp:
        d=Path(tmp)
        path=d/"empty-path";path.mkdir()
        env={**os.environ,"PATH":str(path)}
        profile=[str(driver),"--backend=native","--compile-device=cpu","--target=linux","--sysroot",str(sdk/"sysroot")]
        def run(name,args,expect=0,needle=None):
            start=time.monotonic_ns()
            r=subprocess.run(list(map(str,args)),cwd=d,env=env,capture_output=True,timeout=60)
            ns=time.monotonic_ns()-start
            (evidence/(name+".stdout")).write_bytes(r.stdout)
            (evidence/(name+".stderr")).write_bytes(r.stderr)
            if needle is None:assert r.returncode==expect,(name,r.returncode,r.stderr,r.stdout)
            else:assert 0<r.returncode<126 and needle in r.stderr.decode(errors="replace"),(name,r.returncode,r.stderr)
            report.append({"case":name,"rc":r.returncode,"elapsed_ns":ns})
            print(f"{name} PASS rc={r.returncode} elapsed_ns={ns}")
            return r
        # Each actual C and C++ TU uses the installed header snapshots.
        # Ordinary compile validates true target type/size/alignment/macros.
        for lang,ext in (("c++23","cpp"),("c23","c")):
            name="header-types-"+ext
            source=d/(name+"."+ext)
            source.write_bytes((fixture/"native_sdk_s16"/("header-types."+ext)).read_bytes())
            obj=d/(name+".o");exe=d/name
            run(name+"-compile",[*profile,"-std="+lang,"-c",source,"-o",obj])
            assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
            run(name+"-link",[*profile,"--linker=cxclinker",obj,"-o",exe])
            assert exe.read_bytes()[:6]==b"\x7fELF\x02\x01"
            run(name+"-execute",[exe],expect=42)
        positive="sdk-s16-header-safe"
        src=d/(positive+".cpp");src.write_bytes((fixture/"native_strict_scope"/src.name).read_bytes())
        obj=d/(positive+".o");exe=d/positive;facts=d/(positive+".jsonl")
        run("strict-header-compile",[*profile,"-std=c++23","--strict","--safety-report="+str(facts),"-c",src,"-o",obj])
        events=[json.loads(line) for line in facts.read_text().splitlines()]
        summary=next(e for e in events if e["kind"]=="summary")
        assert summary["accepted"] and summary["validatedABI"] and summary["validatedObject"],summary
        assert summary["sdkInertTypeAliasChecks"]>0 and summary["sdkHeaderInputs"]>0 and summary["noexceptFunctionChecks"]==1,summary
        report[-1]["actualSafetySummary"]=summary
        run("strict-header-link",[*profile,"--linker=cxclinker",obj,"-o",exe])
        run("strict-header-execute",[exe],expect=42)
        # All legal aliases can be declared; unproved runtime width/borrow
        # and unknown pointer-function bodies are not authorized.
        for name,line in (("sdk-s16-header-wide",3),("sdk-s16-header-size",3),
                          ("sdk-s16-header-pointer-call",3),("sdk-s16-header-pointer-alias",3)):
            src=d/(name+".cpp");src.write_bytes((fixture/"native_strict_scope"/src.name).read_bytes())
            obj=d/(name+".o");facts=d/(name+".jsonl")
            run(name,[*profile,"-std=c++23","--strict","--safety-report="+str(facts),"-c",src,"-o",obj],
                needle="CXN0001")
            assert not obj.exists()
            events=[json.loads(row) for row in facts.read_text().splitlines()]
            summary=next(e for e in events if e["kind"]=="summary")
            assert not summary["accepted"],summary
            assert any(e.get("code")=="CXN0001" and e.get("line")==line and Path(e.get("file","")).name==src.name
                       for e in events),events
            report[-1]["actualSafetySummary"]=summary
        # Unlisted standard headers cannot fall through to a host installation.
        src=d/"unknown-header.cpp";src.write_bytes((fixture/"native_sdk_s16"/src.name).read_bytes())
        obj=d/"unknown-header.o"
        rejected=run("undeclared-sdk-header",[*profile,"-std=c++23","-c",src,"-o",obj],
            needle="unknown-header.cpp:1:2: include file not found")
        assert not obj.exists() and rejected.returncode==1
    (evidence/"observations.json").write_text(json.dumps(report,indent=2)+"\n")
    print("NATIVE_SDK_S16_HEADER_CLI_PASS cases="+str(len(report)))
if __name__=="__main__":
    main()
