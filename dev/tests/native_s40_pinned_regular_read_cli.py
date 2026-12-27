#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual isolated Native pinned regular read, not an installed SDK gate."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--root",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--inject-first-read-eintr",action="store_true",
                   help="explicitly authorized labelled strace fault-injection control")
    a=p.parse_args();repo=Path(__file__).resolve().parents[2]
    sdk=a.root.resolve(strict=True);driver=(sdk/"bin/cxc").resolve(strict=True)
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    rows=[]
    def action(label,argv,expected=0,target=False):
        args=list(map(str,argv));trace=out/(label+".trace")
        calls="execve,execveat,connect,exit,exit_group"
        if target:calls+=",openat,fstat,newfstatat,read,close,rename,truncate"
        command=["strace","-f","-q","-e","trace="+calls,"-s","4096","-o",str(trace)]
        if target and a.inject_first_read_eintr:
            command+=["-e","inject=read:error=EINTR:when=1"]
        start=time.monotonic_ns()
        with (out/(label+".stdout")).open("xb") as stdout,(out/(label+".stderr")).open("xb") as stderr:
            result=subprocess.run(command+args,stdout=stdout,stderr=stderr,timeout=120)
        row={"label":label,"argv":args,"traceArgv":command+args,"rc":result.returncode,
             "elapsedNs":time.monotonic_ns()-start}
        rows.append(row);(out/"observations.json").write_text(json.dumps(rows,indent=2))
        if result.returncode!=expected:return False
        text=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',text)==[args[0]],label
        assert "execveat(" not in text and "connect(" not in text,label
        return True
    common=[driver,"--backend=native","--compile-device=cpu","--target=linux","-std=c++23",
            "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-stdio",
            "-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0",
            "-I",repo/"sdk/runtime","-I",repo/"sdk/runtime/include"]
    for label,src in [("provider",repo/"sdk/runtime/native_pinned_regular_read_linux.cpp"),
                      ("consumer",repo/"dev/tests/fixtures/s40-native-pinned-regular-read/main.cpp")]:
        obj=out/(label+".obj")
        if not action(label,common+["--dependency-facts="+str(out/(label+".dependencies.json")),
            "--diagnostic-facts="+str(out/(label+".diagnostics.json")),"-c",src,"-o",obj]):return 1
        dep=json.loads((out/(label+".dependencies.json")).read_bytes())
        assert dep["accepted"] and dep["complete"] and dep["objectBytes"]==obj.stat().st_size
        assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
        for switch,name in [("-Ws","symbols"),("-Wr","relocations"),("-WS","sections")]:
            with (out/(label+"."+name+".txt")).open("xb") as f:
                subprocess.run(["readelf",switch,obj],stdout=f,check=True)
    exe=out/"pinned-read.app"
    if not action("link",[driver,"--backend=native","--compile-device=cpu","--target=linux",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-fno-exceptions","--linker=cxclinker","--link-facts",out/"link.json",
        out/"provider.obj",out/"consumer.obj","-o",exe]):return 1
    fixture=out/"controlled";fixture.mkdir();(fixture/"sub").mkdir()
    for name,data in {"bytes":b"a\0\xffz","empty":b"","swap":b"old!","replacement":b"new?",
                      "short":b"1234","grow":b"1234"}.items():(fixture/name).write_bytes(data)
    (fixture/"linked").symlink_to("bytes");(fixture/"linked_dir").symlink_to("sub",target_is_directory=True)
    os.mkfifo(fixture/"fifo")
    if not action("target",[exe,fixture,fixture/"swap",fixture/"replacement",
        fixture/"short",fixture/"grow"],42,True):return 1
    assert (fixture/"swap").read_bytes()==b"new?" and (fixture/"short").stat().st_size==1
    assert (fixture/"grow").stat().st_size==5
    raw=(out/"target.trace").read_text()
    assert raw.count("rename(")==1 and raw.count("truncate(")==2
    if a.inject_first_read_eintr:assert "EINTR" in raw and "INJECTED" in raw
    summary={"providerObjectBytes":(out/"provider.obj").stat().st_size,
             "consumerObjectBytes":(out/"consumer.obj").stat().st_size,
             "executableBytes":exe.stat().st_size,"targetRc":42,
             "faultInjection":a.inject_first_read_eintr,"controlledMutationOnly":True,
             "ordinaryNativeOnly":True,"installedSdkGate":False}
    (out/"actual-observation.json").write_text(json.dumps(summary,indent=2))
    print(json.dumps(summary));return 0
if __name__=="__main__":raise SystemExit(main())
