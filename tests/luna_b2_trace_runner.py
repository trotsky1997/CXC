#!/usr/bin/env python3
"""Run original unchanged fixture under observational subprocess recording.
Actual argv is forwarded unchanged; no replacement compiler, status or output."""
import json
from pathlib import Path
import runpy
import subprocess
import sys

trace=Path(sys.argv[1])
script=Path(sys.argv[2])
arguments=sys.argv[3:]
real_run=subprocess.run
def observed(*args,**kwargs):
    cmd=args[0] if args else kwargs.get("args")
    try:
        result=real_run(*args,**kwargs)
    except BaseException as exc:
        with trace.open("a",encoding="utf-8") as f:
            f.write(json.dumps({"argv":[str(v) for v in cmd],"exception":str(exc)})+"\n")
        raise
    def content(x):
        return x.decode("utf8",errors="replace") if isinstance(x,bytes) else x
    record={"argv":[str(v) for v in cmd],"cwd":str(kwargs.get("cwd","")),"returncode":result.returncode,
            "stdout":content(result.stdout),"stderr":content(result.stderr),"artifacts":{}}
    candidates=[]
    for i,value in enumerate(cmd):
        value=str(value)
        if value=="--compile-facts" and i+1<len(cmd):candidates.append(str(cmd[i+1]))
        if value.startswith("-fcx-safety-report="):candidates.append(value.split("=",1)[1])
        if value=="-output" and i+1<len(cmd):candidates.extend([str(cmd[i+1]),str(cmd[i+1])+".cxmap"])
    for name in candidates:
        p=Path(name)
        if p.is_file() and p.stat().st_size<=1_048_576:
            record["artifacts"][name]=p.read_text(encoding="utf8",errors="replace")
    with trace.open("a",encoding="utf-8") as f:f.write(json.dumps(record,ensure_ascii=False)+"\n")
    return result
subprocess.run=observed
sys.argv=[str(script),*arguments]
runpy.run_path(str(script),run_name="__main__")
