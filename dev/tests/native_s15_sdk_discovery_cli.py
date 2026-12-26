#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""The S15 driver-only shape must fail under the complete S16 SDK contract.

The S15 release retains its original discovery tests. S16's actual complete
SDK discovery and unrequested-tree invariance are covered using the genuine
installed root in native_s16_sdk_runtime_trace_cli.py.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    a=p.add_mutually_exclusive_group(required=True)
    a.add_argument("--strace",type=Path);a.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path)
    a=p.parse_args()
    cxc=a.compiler.resolve(strict=True)
    if a.audit_log and not a.strace:p.error("--audit-log requires --strace")
    with tempfile.TemporaryDirectory(prefix="cxc-s16-old-sdk-") as tmp:
        root=Path(tmp).resolve()/"incomplete"
        bin=root/"bin";bin.mkdir(parents=True);driver=bin/"cxc";shutil.copy2(cxc,driver)
        config=root/"share/cxc";config.mkdir(parents=True);(root/"sysroot").mkdir()
        (config/"sdk.json").write_text(json.dumps({
            "schema":"cxc.sdk.v1","profile":"native-minimal","version":"0.1.0","host":"linux",
            "triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc","sysroot":"sysroot",
            "files":{"bin/cxc":{"kind":"native-driver"}}})+"\n")
        argv=[str(driver),"sdk","inspect","--root",str(root),"--target","linux-x64","--json"]
        trace=root/"exec.log"
        cmd=[str(a.strace.resolve(strict=True)),"-f","-qq","-s","512","-e","trace=execve,execveat,openat,openat2,newfstatat,read,pread64,getdents64","-o",str(trace),"--",*argv] if a.strace else argv
        start=time.monotonic_ns()
        r=subprocess.run(cmd,capture_output=True,text=True,timeout=60)
        ns=time.monotonic_ns()-start
        assert r.returncode==2 and "native SDK files are missing required components" in r.stderr and not r.stdout.strip(),(r.returncode,r.stderr,r.stdout)
        count=0
        if a.strace:
            raw=trace.read_text()
            paths=[json.loads(v) for v in re.findall(r'execve\(("(?:[^"\\]|\\.)*"),',raw)]
            assert paths and all(Path(s).resolve()==driver.resolve() for s in paths) and "execveat(" not in raw,raw
            assert not any("getdents64(" in s and str(root) in s for s in raw.splitlines()),raw
            if a.audit_log:a.audit_log.resolve().write_text(raw)
            count=len(paths)
        print(f"S16_REJECT_INCOMPLETE_S15_SDK_PASS rc=2 elapsed_ns={ns} exec_audit={'passed' if a.strace else 'not-observed'} observed_cxc_execs={count}")
if __name__=="__main__":main()
