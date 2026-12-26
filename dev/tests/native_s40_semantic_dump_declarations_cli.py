#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile-only actual production declaration closure; no stream implementation claim."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;repo=Path(__file__).resolve().parents[2]
    source=repo/"dev/tests/fixtures/native_semantic_dump_declarations/main.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    trace=out/"compile.trace";deps=out/"dependencies.json";obj=out/"declarations.obj"
    args=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
          "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++",
          "-I",repo/"dev/src","--dependency-facts="+str(deps),"-c",source,"-o",obj]
    t=time.monotonic()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*map(str,args)],
        cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=120)
    elapsed=time.monotonic()-t;(out/"compile.stdout").write_bytes(q.stdout);(out/"compile.stderr").write_bytes(q.stderr)
    event={"label":"actual-declaration-compile","argv":list(map(str,args)),"rc":q.returncode,"elapsedSeconds":elapsed}
    (out/"events.json").write_text(json.dumps([event],indent=2))
    raw=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==[str(driver)] and "execveat(" not in raw and "connect(" not in raw
    assert q.returncode==0,(q.returncode,q.stderr)
    d=json.loads(deps.read_text());actual={Path(x["path"]).resolve() for x in d["inputs"]}
    base=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include"
    wanted={source,*[repo/"dev/src/sema"/name for name in ("semantic_dump.h","semantics_dump.h","editor_facts_dump.h")],
            base/"iosfwd",base/"cx/iosfwd_declarations.hpp",base/"cx/native_string_fwd.hpp"}
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size and obj.read_bytes().startswith(b"\x7fELF")
    assert wanted<=actual,(wanted-actual)
    assert not any(x.name in ("ostream","analyzer.h","semantic_graph.h","semantic_unit.h") for x in actual)
    result={"scope":"actual-native-semantic-dump-declarations-only","actions":[event],"actualInputs":len(actual),
            "inputBytes":d["inputBytes"],"probeAttempts":d["probeAttempts"],"objectBytes":obj.stat().st_size,
            "actualCompileTimeTypeChecks":7,"streamImplementationCompiled":False,"linkOrTargetClaim":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
