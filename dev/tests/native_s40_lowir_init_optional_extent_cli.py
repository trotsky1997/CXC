#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Physical exact existing production initialization-record optional boundary."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--readelf",default="readelf")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];src=repo/"dev/tests/fixtures/native_lowir_init_optional_extent"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];result={"scope":"actual-production-lowir-initialization-record-optional-extent",
        "actions":actions,"strict":False,"gpu":False,"link":False,"target":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    def run(label,argv,tracecalls=None):
        argv=list(map(str,argv));t=time.monotonic_ns()
        if tracecalls:
            trace=out/(label+".trace");cmd=[a.strace,"-f","-qq","-e","trace="+tracecalls,"-s","8192","-o",str(trace),*argv]
        else:cmd=argv
        q=subprocess.run(cmd,cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},
                         stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):(out/(label+suffix)).write_bytes(data)
        save("observed")
        if tracecalls:assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[argv[0]]
        return q
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src"]
    def compile(stem):
        dep=out/(stem+".dependencies.json");diag=out/(stem+".diagnostics.json");obj=out/(stem+".obj")
        q=run(stem,[*flags,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src/(stem+".cpp"),"-o",obj],"execve")
        if q.returncode:assert not obj.exists();return q
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and d["accepted"] and d["source"]==str(src/(stem+".cpp"))
        assert d["objectBytes"]==len(data)
        actions[-1].update(objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        return q
    q=compile("positive")
    if q.returncode:save("blocked-real-header");print(json.dumps(result));return 2
    q=run("physical",[a.readelf,"-Ws",out/"positive.obj"])
    if q.returncode:save("blocked-physical");return 2
    symbols={}
    for l in q.stdout.decode().splitlines():
        fields=l.split()
        if len(fields)==8 and fields[3]=="OBJECT" and fields[4]=="GLOBAL" and fields[-1] in (
            "lowir_init_record_extent","lowir_init_record_alignment","lowir_scalar_optional_extent"):
            symbols[fields[-1]]=int(fields[2])
    assert len(symbols)==3,symbols
    result["physical"]=symbols
    if symbols["lowir_init_record_extent"]<=64 and symbols["lowir_init_record_alignment"]<=16:
        save("actual-record-fits");print(json.dumps(result));return 2
    q=compile("negative")
    if q.returncode==0:save("unexpected-record-optional-accepted");print(json.dumps(result));return 2
    d=json.loads((out/"negative.diagnostics.json").read_text())
    rows=d["diagnostics"]
    assert any(r["message"]=="static assertion failed" and r["location"]["file"].endswith("/cx/native_optional.hpp")
               and r["location"]["line"]==39 for r in rows),rows
    save("accepted-boundary");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
