#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual installed Native pinned regular read: exact selected member and consumer."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--root",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--candidate",type=Path,required=True,help="actual retained direct provider object")
    p.add_argument("--inject-first-read-eintr",action="store_true",
                   help="explicitly authorized labelled strace fault-injection control")
    a=p.parse_args();repo=Path(__file__).resolve().parents[2]
    sdk=a.root.resolve(strict=True);driver=(sdk/"bin/cxc").resolve(strict=True)
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-fs-paths/libcxrt-fs-paths.a"
    installed=archive.read_bytes();expected=a.candidate.resolve(strict=True).read_bytes()
    assert installed[:8]==b"!<arch>\n" and len(expected)==9824 and expected[:6]==b"\x7fELF\x02\x01"
    members=[];pos=8
    while pos<len(installed):
        assert len(installed)-pos>=60 and installed[pos+58:pos+60]==b"`\n"
        name=installed[pos:pos+16].rstrip();n=int(installed[pos+48:pos+58]);pos+=60
        assert n>=0 and pos+n<=len(installed)
        members.append((name,installed[pos:pos+n]));pos+=n+(n&1)
    assert pos==len(installed)
    assert [m[0] for m in members]==[b"/",b"paths.obj/",b"canonical.obj/",b"directory.obj/",b"pinnedread.obj/"]
    assert members[-1][1]==expected,"installed member differs from actual retained provider"
    header=sdk/"sysroot/usr/lib/cxc/freestanding-fs-paths/include/cx/native_pinned_regular_read_linux.hpp"
    assert header.read_bytes()==(repo/"sdk/runtime/include/cx/native_pinned_regular_read_linux.hpp").read_bytes()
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
            "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime",
            "-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0",
            "-I",repo/"sdk/runtime"]
    for label,src in [("consumer",repo/"dev/tests/fixtures/s40-native-pinned-regular-read/main.cpp")]:
        obj=out/(label+".obj")
        if not action(label,common+["--dependency-facts="+str(out/(label+".dependencies.json")),
            "--diagnostic-facts="+str(out/(label+".diagnostics.json")),"-c",src,"-o",obj]):return 1
        dep=json.loads((out/(label+".dependencies.json")).read_bytes())
        assert dep["accepted"] and dep["complete"] and dep["objectBytes"]==obj.stat().st_size
        rows_for_header=[i for i in dep["inputs"] if i["path"]==str(header)]
        assert len(rows_for_header)==1
        st=header.stat();identity=rows_for_header[0]
        assert (identity["device"],identity["inode"],identity["bytes"])==(st.st_dev,st.st_ino,st.st_size)
        assert not any(i["path"]==str(repo/"sdk/runtime/include/cx/native_pinned_regular_read_linux.hpp") for i in dep["inputs"])

        assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
        for switch,name in [("-Ws","symbols"),("-Wr","relocations"),("-WS","sections")]:
            with (out/(label+"."+name+".txt")).open("xb") as f:
                subprocess.run(["readelf",switch,obj],stdout=f,check=True)
    exe=out/"pinned-read.app"
    if not action("link",[driver,"--backend=native","--compile-device=cpu","--target=linux",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
        "-fno-exceptions","--linker=cxclinker","--link-facts",out/"link.json",
        out/"consumer.obj","-o",exe]):return 1
    proof=json.loads((out/"link.json").read_bytes())["proof"]
    assert proof["accepted"] and proof["sdkFsPathsMembersDecoded"]==4 and proof["sdkFsPathsMembersSelected"]==1
    assert proof["sdkFsPathsArchive"]==str(archive)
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
    summary={"providerObjectBytes":len(expected),"selectedFsPathsArchiveBytes":len(installed),
             "selectedFsPathsMembers":3,"selectedPinnedReadMember":1,"selectedHeaderIdentity":identity,
             "consumerObjectBytes":(out/"consumer.obj").stat().st_size,
             "executableBytes":exe.stat().st_size,"targetRc":42,
             "faultInjection":a.inject_first_read_eintr,"controlledMutationOnly":True,
             "ordinaryNativeOnly":True,"installedSdkGate":True}
    (out/"actual-observation.json").write_text(json.dumps(summary,indent=2))
    print(json.dumps(summary));return 0
if __name__=="__main__":raise SystemExit(main())
