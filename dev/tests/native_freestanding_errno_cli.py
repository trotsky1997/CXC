#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual optional errno SDK, physical TLS link, proof boundary and invalid selected material."""
import argparse,json,os,shutil,struct,subprocess,tempfile,time
from pathlib import Path

def enlarge_actual_tls(data):
    # Alter only the genuine copied runtime member's TLS section extent.
    image=bytearray(data)
    assert image[:8]==b"!<arch>\n"
    cursor=8
    member=None
    while cursor<len(image):
        header=image[cursor:cursor+60]
        assert len(header)==60 and header[58:]==b'\x60\n'
        size=int(header[48:58].decode().strip())
        start=cursor+60
        assert start+size<=len(image)
        if bytes(header[:16]).decode().strip()=="errno.obj/":
            assert member is None;member=(start,size)
        cursor=start+size+(size%2)
    assert member
    offset,n=member
    assert image[offset:offset+6]==b"\x7fELF\x02\x01"
    shoff=struct.unpack_from("<Q",image,offset+40)[0]
    entsize,count=struct.unpack_from("<HH",image,offset+58)
    assert entsize==64 and shoff+entsize*count<=n
    found=[]
    for j in range(count):
        section=offset+shoff+j*entsize
        flags=struct.unpack_from("<Q",image,section+8)[0]
        if flags&0x400:found.append(section)
    assert len(found)==1 and struct.unpack_from("<Q",image,found[0]+32)[0]==4
    struct.pack_into("<Q",image,found[0]+32,8)
    return image

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--remaining-only",action="store_true",help="complete only the two archive inspections after a saved real selected-inspect receipt")
    a=p.parse_args();root=a.root.resolve(strict=True);e=a.directory.resolve();e.mkdir(parents=True,exist_ok=True)
    compiler=root/"bin/cxc";sysroot=root/"sysroot"
    base=[str(compiler),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sysroot)]
    selected=[*base,"--sdk-component=freestanding-errno","-ffreestanding"]
    seen={}
    with tempfile.TemporaryDirectory(dir=root.parent,prefix="errno-") as work:
        d=Path(work)
        def run(label,cmd,rc=0,reject=False):
            start=time.monotonic_ns();r=subprocess.run(list(map(str,cmd)),cwd=d,capture_output=True,timeout=60)
            seen[label]={"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
            (e/(label+".stdout")).write_bytes(r.stdout);(e/(label+".stderr")).write_bytes(r.stderr)
            assert (0<r.returncode<126 if reject else r.returncode==rc),(label,r.returncode,r.stderr,r.stdout)
            return r
        def inspect(label,root,selection=False,reject=False):
            args=[root/"bin/cxc","sdk","inspect","--root",root,"--target","linux-x64","--json"]
            if selection:args+=["--component","freestanding-errno"]
            rr=run(label,args,reject=reject)
            if reject:return
            v=json.loads(rr.stdout);seen[label]["report"]=v
            return v
        if a.remaining_only:
            # Resume only after saved genuine selected discovery and existing raw
            # earlier actions. The corrupt copy is created on the SDK filesystem
            # so hardlinks never cross a durable Windows receipt mount.
            for label in ("default-inspect","selected-inspect","ordinary-compile","link","execute","unselected","hosted-selection","strict-unproved"):
                assert (e/(label+".stdout")).is_file() and (e/(label+".stderr")).is_file()
            explicit=json.loads((e/"selected-inspect.stdout").read_text())
            assert explicit["accepted"] and explicit["root"]==str(root) and explicit["selectedComponents"]==["core","freestanding-errno"]
            c=explicit["components"]["freestanding-errno"]
            archive=Path(c["archive"]);assert archive.is_relative_to(root) and archive.is_file()
            before=archive.read_bytes()
            bad=d/"changed-sdk";shutil.copytree(root,bad,copy_function=os.link)
            corrupted=bad/archive.relative_to(root)
            replacement=enlarge_actual_tls(before)
            corrupted.unlink();corrupted.write_bytes(replacement)
            inspect("changed-unselected",bad)
            inspect("changed-selected",bad,True,reject=True)
            assert archive.read_bytes()==before
            (e/"remaining-observations.json").write_text(json.dumps(seen,indent=2)+"\n")
            print("S40_FREESTANDING_ERRNO_REMAINING_PASS",len(seen))
            return
        default=inspect("default-inspect",root)
        assert default["installedComponents"]==["core","freestanding-errno"] and default["selectedComponents"]==["core"]
        assert default["work"]["errnoHeaderFiles"]==default["work"]["errnoHeaderBytes"]==default["work"]["errnoArchiveBytes"]==0
        explicit=inspect("selected-inspect",root,True)
        assert explicit["selectedComponents"]==["core","freestanding-errno"] and explicit["profile"]=="native-freestanding-errno"
        assert explicit["capabilities"]["freestandingErrnoScope"]=="native-freestanding-errno-v1"
        c=explicit["components"]["freestanding-errno"];work=explicit["work"]
        include=Path(c["includePath"]);archive=Path(c["archive"])
        assert c["headerFiles"]==work["errnoHeaderFiles"]==3 and work["errnoHeaderBytes"]==0
        assert c["headerExtentBytes"]==sum((include/n).stat().st_size for n in ("cerrno","cx/cerrno.hpp","cx/errno.hpp"))
        assert c["archiveBytes"]==archive.stat().st_size==work["errnoArchiveBytes"] and c["archiveMembers"]==work["errnoArchiveMembers"]==1
        src=d/"errno.cpp";obj=d/"errno.obj";dep=d/"errno-deps.json"
        src.write_text('''#include <cerrno>
#if __STDC_HOSTED__ != 0
#error selected Native C++ header environment must be freestanding
#endif
int main() {
  errno = EINTR;
  int* saved = cx_errno_location();
  if (*saved != EINTR || saved != &errno) return 1;
  *saved = EINVAL;
  if (errno != EINVAL) return 2;
  if (cx_errno_from_os(9) != EBADF || cx_errno_from_os(75) != EOVERFLOW) return 3;
  if (cx_errno_from_os(0) != 0 || cx_errno_from_os(999) != EIO) return 4;
  return 42;
}
''')
        run("ordinary-compile",[*selected,"-O0","--dependency-facts="+str(dep),"-c",src,"-o",obj])
        deps=json.loads(dep.read_text());seen["ordinary-compile"]["dependencies"]=deps
        assert deps["accepted"] and deps["complete"] and deps["objectBytes"]==obj.stat().st_size
        assert {Path(x["path"]) for x in deps["inputs"]}=={src,*(include/n for n in ("cerrno","cx/cerrno.hpp","cx/errno.hpp"))}
        exe=d/"errno.exe";link=d/"link.json"
        run("link",[*selected,"--linker=cxclinker","--link-facts",link,obj,"-o",exe])
        proof=json.loads(link.read_text())["proof"];seen["link"]["proof"]=proof
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["runtimeTlsStartup"]
        assert proof["sdkErrnoArchive"]==str(archive) and proof["sdkErrnoMembersDecoded"]==proof["sdkErrnoMembersSelected"]==1
        assert proof["runtimeTlsMemoryBytes"]>=4 and proof["runtimeTlsRelocations"]>0
        run("execute",[exe],42)
        run("unselected",[*base,"-c",src,"-o",d/"unselected.obj"],reject=True)
        assert not (d/"unselected.obj").exists()
        run("hosted-selection",[*base,"--sdk-component=freestanding-errno","-c",src,"-o",d/"hosted.obj"],reject=True)
        assert not (d/"hosted.obj").exists()
        strict=d/"strict.cpp";strict.write_text("#include <cerrno>\nint main(){return errno;}\n")
        report=d/"strict.jsonl";diag=d/"strict.json"
        run("strict-unproved",[*selected,"--strict","--safety-report="+str(report),"--diagnostic-facts="+str(diag),"-c",strict,"-o",d/"strict.obj"],reject=True)
        assert not (d/"strict.obj").exists()
        # Actual Native scope can reject the unproved header declarations
        # before reading errno; record the genuine diagnostic without claiming a more specific rule.
        diagnostic=json.loads(diag.read_text());assert not diagnostic["accepted"] and diagnostic["diagnosticCount"]>0
        seen["strict-unproved"]["diagnostics"]=diagnostic
        bad=d/"changed-sdk";shutil.copytree(root,bad,copy_function=os.link)
        corrupted=bad/archive.relative_to(root)
        replacement=enlarge_actual_tls(archive.read_bytes())
        corrupted.unlink();corrupted.write_bytes(replacement)
        inspect("changed-unselected",bad)
        inspect("changed-selected",bad,True,reject=True)
    (e/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
    print("S40_FREESTANDING_ERRNO_PASS",len(seen))
if __name__=="__main__":main()
