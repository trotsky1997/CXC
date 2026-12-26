#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual scoped editor counted JSON bytes and sticky borrowed sink failure."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    repo=Path(__file__).resolve().parents[2];source=Path(__file__).resolve().parent/"fixtures/native_editor_json_bytes/main.cpp"
    required={source,repo/"dev/src/sema/editor_json_bytes.h",repo/"dev/src/support/quoted_byte_runs.h",repo/"dev/src/support/byte_output.h"}
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    rows=[]
    def run(label,argv,expected):
        start=time.monotonic_ns();trace=out/(label+".trace")
        q=subprocess.run(["strace","-f","-qq","-e","trace=execve,execveat,connect,openat,close,write,mmap,munmap","-s","8192","-o",str(trace),*map(str,argv)],cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180)
        elapsed=time.monotonic_ns()-start;(out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
        rows.append({"label":label,"argv":list(map(str,argv)),"rc":q.returncode,"elapsedNs":elapsed,"executed":executed});(out/"observations.json").write_text(json.dumps(rows,indent=2))
        assert executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw and q.returncode==expected,(label,q.returncode,q.stderr)
        return q,raw
    obj=out/"editor-json.obj";dep=out/"dependencies.json";typed=out/"typed.json";app=out/"editor-json.app";link=out/"link.json"
    run("compile",[*flags,f"--dependency-facts={dep}",f"--typed-facts={typed}","-c",source,"-o",obj],0)
    d=json.loads(dep.read_text());t=json.loads(typed.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size and required<=paths and t["accepted"] and t["safety"]=="ordinary-native"
    assert obj.read_bytes().startswith(b"\x7fELF")
    run("link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",app],0)
    proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size and proof["sdkOutputMembersSelected"]==1
    readonly=out/"read-only.bin";readonly.write_bytes(b"task-owned input")
    q,raw=run("target",[app],42)
    expected=b'"a\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u001f'+bytes((0x80,0xff,0x7f))+b'z"\nEDITOR_JSON_BYTES_PASS runCalls:3 runBytes:7 failedAttempts:2\n'
    assert q.stdout==expected and not q.stderr and readonly.read_bytes()==b"task-owned input",(q.stdout,expected)
    lines=raw.splitlines();opened=[(i,re.search(r'openat\(AT_FDCWD, "read-only\.bin", O_RDONLY[^)]*\)\s+= (\d+)$',line)) for i,line in enumerate(lines)]
    opened=[(i,m) for i,m in opened if m];assert len(opened)==1
    i,m=opened[0];fd=m[1];closes=[j for j in range(i+1,len(lines)) if re.search(rf'\bclose\({fd}\)\s+= 0$',lines[j])]
    assert len(closes)==1 and not any(re.search(rf'\bwrite\({fd},',line) for line in lines[i+1:closes[0]])
    writes=re.findall(r"\bwrite\(1, .*?\)\s+= (\d+)$",raw,re.M)
    assert sum(map(int,writes))==len(q.stdout)
    mapped=re.findall(r"\bmmap\(NULL, (\d+), .*?\)\s+= (0x[0-9a-f]+)$",raw,re.M)
    released=re.findall(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",raw,re.M)
    (out/"target-work.json").write_text(json.dumps({"actualStdoutBytes":len(q.stdout),"stdoutWrites":len(writes),"mappedExtents":mapped,"releasedExtents":released,"readonlyWriteAttempts":0,"plainRunCalls":3,"plainRunBytes":7,"failedEmitAttempts":2},indent=2))
    print("S40_EDITOR_JSON_BYTES_NATIVE_PASS actions=3")
if __name__=="__main__":main()
