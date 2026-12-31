#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual aligned LP64 atomic strong count, not a concurrent owner claim."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import time


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    p.add_argument("--strace",default="/usr/bin/strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    out=a.directory.resolve()
    out.mkdir(parents=True,exist_ok=False)
    root=Path(__file__).resolve().parents[2]
    src=root/"dev/tests/fixtures/native_shared_count/main.cpp"
    header=(root/"sdk/runtime/include/cx/native_shared_count.hpp").resolve(strict=True)
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++23","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
          "-ffreestanding","--sdk-component=freestanding-runtime","-O0"]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH",
                "C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
        env.pop(key,None)
    actions={}
    started=time.monotonic_ns()

    def run(label,argv,expected):
        trace=out/(label+".trace")
        before=time.monotonic_ns()
        r=subprocess.run([a.strace,"-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                          "-o",str(trace),*map(os.fspath,argv)],cwd=out,env=env,capture_output=True,timeout=120)
        elapsed=time.monotonic_ns()-before
        (out/(label+".stdout")).write_bytes(r.stdout)
        (out/(label+".stderr")).write_bytes(r.stderr)
        (out/(label+".exit")).write_text(str(r.returncode))
        raw=trace.read_text()
        executed=re.findall(r'execve\("([^"]+)"',raw)
        actions[label]={"rc":r.returncode,"elapsedNs":elapsed,"actualExecves":executed}
        assert executed==[os.fspath(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode==expected,(label,r.stderr)
        return r

    obj,typed,deps=out/"witness.obj",out/"typed.json",out/"deps.json"
    run("ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
    t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert d["accepted"] and d["complete"] and d["cacheable"] and d["objectBytes"]==obj.stat().st_size
    assert {x["path"] for x in d["inputs"]}==set(t["dependencies"])|{str(src)}
    assert {Path(x).resolve(strict=True) for x in t["dependencies"]}=={header}
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
    # Read actual generated x86-64 instructions and ELF symbols, not a
    # source assertion or an externally supplied atomic library.
    dis=subprocess.run(["/usr/bin/objdump","-d",str(obj)],capture_output=True,text=True,check=True).stdout
    sym=subprocess.run(["/usr/bin/readelf","-Ws",str(obj)],capture_output=True,text=True,check=True).stdout
    (out/"witness.disassembly.txt").write_text(dis)
    (out/"witness.symbols.txt").write_text(sym)
    cas=[line.strip() for line in dis.splitlines() if re.search(r"\block\s+cmpxchg",line)]
    xadd=[line.strip() for line in dis.splitlines() if re.search(r"\block\s+xadd",line)]
    assert cas and xadd,(cas,xadd)
    # Source operand must be a 64-bit register, not merely a 64-bit
    # address register on a narrower memory operation.
    assert any(re.search(r"cmpxchgq?\s+%r(?:ax|bx|cx|dx|si|di|[89]|1[0-5]),",line) for line in cas)
    assert any(re.search(r"xaddq?\s+%r(?:ax|bx|cx|dx|si|di|[89]|1[0-5]),",line) for line in xadd)
    assert not re.search(r"\bUND\s+__atomic_",sym)
    app,facts=out/"witness.app",out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result=run("target",[app],42)
    assert result.stdout==result.stderr==b""
    negative,diag=out/"strict.obj",out/"strict.diag.json"
    run("strict-refusal",[*base,"--strict","--safety-report="+str(out/"strict.safety.jsonl"),
                         "--diagnostic-facts="+str(diag),"-c",src,"-o",negative],1)
    strict=json.loads(diag.read_text())
    assert not negative.exists() and not strict["accepted"] and any(x["stage"]=="strict" for x in strict["diagnostics"])
    observation={"scope":"native-lp64-strong-count-atomic-kernel",
                 "fullNativeStrictSelfBootstrapAccepted":False,"concurrentOwnerProved":False,
                 "compileTimeAssertions":2,"targetValidatedChecks":10,
                 "successfulRetains":1025,"successfulReleases":1026,"refusedRetains":3,
                 "physicalLockedCompareExchange":cas,"physicalLockedExchangeAdd":xadd,
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "objectBytes":obj.stat().st_size,"executableBytes":app.stat().st_size,"link":proof,
                 "strictDiagnostics":strict,"actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
