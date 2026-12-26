#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build and atomically install the current native-only minimal SDK closure."""
import argparse
import ctypes
import json
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import time

SDK=Path(__file__).resolve().parent
HEADERS=("limits.h","stdint.h","stddef.h","string.h","climits","cstdint","cstddef","cstring")
ARCHIVE="sysroot/usr/lib/libcxrt-minimal.a"
MAX_OBJECT=1024*1024

def ordinary(path,directory=False):
    path=Path(path)
    for parent in reversed(path.absolute().parents):
        if not stat.S_ISDIR(parent.lstat().st_mode):
            raise ValueError("linked or non-directory SDK path: "+str(parent))
    s=path.lstat()
    if not (stat.S_ISDIR(s.st_mode) if directory else stat.S_ISREG(s.st_mode)):
        raise ValueError("wrong or linked SDK input kind: "+str(path))
    return s

def actual(command):
    start=time.monotonic_ns()
    result=subprocess.run([str(x) for x in command],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,timeout=120)
    if result.returncode:
        raise ValueError("actual Native SDK command failed: "+result.stderr.strip())
    return result.stdout,time.monotonic_ns()-start

def elf_symbols(data):
    """Use the actual emitted ELF64 symbol table to construct GNU ar index."""
    if len(data)<64 or len(data)>MAX_OBJECT or data[:6]!=b"\x7fELF\x02\x01":
        raise ValueError("runtime object must be bounded little-endian ELF64")
    if struct.unpack_from("<HH",data,16)!=(1,62):
        raise ValueError("runtime object must be x86-64 ET_REL")
    shoff=struct.unpack_from("<Q",data,40)[0]
    shentsize,shnum=struct.unpack_from("<HH",data,58)
    if shentsize!=64 or not shnum or shoff>len(data) or shnum>(len(data)-shoff)//64:
        raise ValueError("invalid runtime ELF section table")
    sections=[struct.unpack_from("<II4QII2Q",data,shoff+i*64) for i in range(shnum)]
    tables=[s for s in sections if s[1]==2]
    if len(tables)!=1: raise ValueError("runtime object must have one symbol table")
    sym=tables[0];off,size,link,entsize=sym[4],sym[5],sym[6],sym[9]
    if entsize!=24 or size%24 or off>len(data) or size>len(data)-off or link>=shnum or sections[link][1]!=3:
        raise ValueError("invalid runtime object symbol table")
    st=sections[link];so,sz=st[4],st[5]
    if so>len(data) or sz>len(data)-so: raise ValueError("invalid runtime string table")
    names=data[so:so+sz]
    result=[]
    for i in range(size//24):
        name,info,_,section,_,_=struct.unpack_from("<IBBHQQ",data,off+i*24)
        if not name or info>>4==0 or section==0:continue
        if name>=len(names):raise ValueError("invalid runtime symbol name offset")
        end=names.find(b"\x00",name)
        if end<0:raise ValueError("unterminated runtime symbol name")
        result.append(names[name:end])
    if not result or len(set(result))!=len(result):raise ValueError("missing or duplicate runtime export names")
    return result

def ar_header(name,size):
    fields=(name.ljust(16),b"0".ljust(12),b"0".ljust(6),b"0".ljust(6),b"100644".ljust(8),str(size).encode().ljust(10),b"`\n")
    h=b"".join(fields)
    if len(h)!=60:raise ValueError("archive member header is too large")
    return h

def archive_bytes(members):
    names=[(i,n) for i,(_,data) in enumerate(members) for n in elf_symbols(data)]
    if len({n for _,n in names})!=len(names):raise ValueError("duplicate runtime archive providers")
    index_size=4+4*len(names)+sum(len(n)+1 for _,n in names)
    cursor=8+60+index_size+(index_size%2)
    offsets=[]
    for _,data in members:
        offsets.append(cursor);cursor+=60+len(data)+(len(data)%2)
    if cursor>MAX_OBJECT:raise ValueError("minimal runtime archive exceeds bound")
    index=struct.pack(">I",len(names))+b"".join(struct.pack(">I",offsets[i]) for i,_ in names)+b"".join(n+b"\x00" for _,n in names)
    result=bytearray(b"!<arch>\n"+ar_header(b"/",len(index))+index)
    if len(result)%2:result+=b"\n"
    for name,data in members:
        result+=ar_header(name.encode("ascii")+b"/",len(data))+data
        if len(result)%2:result+=b"\n"
    assert len(result)==cursor
    return bytes(result)

def publish_new(source,destination):
    # Linux-only stage profile. Do not overwrite even a concurrent empty
    # destination directory. No shell, host compiler, external archiver.
    libc=ctypes.CDLL(None,use_errno=True)
    fn=getattr(libc,"renameat2",None)
    if fn is None:raise ValueError("atomic no-replace SDK installation unavailable")
    fn.argtypes=[ctypes.c_int,ctypes.c_char_p,ctypes.c_int,ctypes.c_char_p,ctypes.c_uint]
    if fn(-100,os.fsencode(source),-100,os.fsencode(destination),1)!=0:
        raise OSError(ctypes.get_errno(),"cannot publish a new SDK root",str(destination))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--root",required=True,type=Path)
    p.add_argument("--target",required=True)
    p.add_argument("--json",action="store_true",required=True)
    a=p.parse_args()
    if a.target!="linux-x64":raise ValueError("unsupported Native SDK target: "+a.target)
    root=a.root
    if not root.is_absolute() or root==root.parent or root!=Path(os.path.normpath(root)):
        raise ValueError("SDK root must be an explicit new absolute normalized path")
    ordinary(root.parent,True)
    if os.path.lexists(root):raise ValueError("SDK root already exists: "+str(root))
    compiler=a.compiler.absolute();s=ordinary(compiler)
    if not s.st_mode&0o111:raise ValueError("Native CXC is not executable")
    version=json.loads(actual([compiler,"--backend=native","--compile-device=cpu","--version","--json"])[0])
    if version.get("frontend")!="CXCfronted" or version.get("sdkDiscoverySchema")!="cxc.native-sdk-discovery.v1":
        raise ValueError("current Native CXC SDK producer is required")
    stage=Path(tempfile.mkdtemp(prefix=".cxc-native-sdk-",dir=root.parent))
    committed=False
    try:
        (stage/"bin").mkdir()
        (stage/"sysroot/usr/include").mkdir(parents=True)
        (stage/"sysroot/usr/lib").mkdir(parents=True)
        (stage/"share/cxc").mkdir(parents=True)
        build=stage/"build";build.mkdir()
        driver=stage/"bin/cxc"
        shutil.copy2(compiler,driver)
        files={"bin/cxc":{"kind":"native-driver"}}
        header_bytes=0
        for name in HEADERS:
            src=SDK/"native-minimal/include"/name
            size=ordinary(src).st_size
            if not 0<size<=65536:raise ValueError("invalid bounded native header: "+name)
            rel="sysroot/usr/include/"+name
            shutil.copy2(src,stage/rel)
            files[rel]={"kind":"native-header"}
            header_bytes+=size
        members=[];build_elapsed=0
        for name in ("memory","string"):
            src=SDK/"runtime"/(name+".cpp");ordinary(src)
            obj=build/(name+".obj")
            _,elapsed=actual([driver,"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-O0","-nostdinc","-nostdinc++","-c",src,"-o",obj])
            build_elapsed+=elapsed
            size=ordinary(obj).st_size
            if not 0<size<=MAX_OBJECT:raise ValueError("invalid actual SDK runtime object")
            members.append((name+".obj",obj.read_bytes()))
        archive=archive_bytes(members)
        (stage/ARCHIVE).write_bytes(archive)
        files[ARCHIVE]={"kind":"native-runtime-archive"}
        (stage/"share/cxc/sdk.json").write_text(json.dumps({"schema":"cxc.sdk.v1","profile":"native-minimal",
            "version":version["version"],"host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc","sysroot":"sysroot","files":files},separators=(",",":")))
        for name,_ in members:(build/name).unlink()
        build.rmdir()
        def discovery(prefix):
            raw,_=actual([prefix/"bin/cxc","sdk","inspect","--root",prefix,"--target","linux-x64","--json"])
            d=json.loads(raw)
            if not d.get("accepted") or d.get("root")!=str(prefix) or d["work"]["archiveMembers"]!=2:
                raise ValueError("actual Native SDK discovery did not accept complete installation")
            return d
        discovery(stage)
        stage_stat=stage.stat()
        publish_new(stage,root)
        committed=True
        try: discovered=discovery(root)
        except Exception:
            # Remove only the directory this installation just published,
            # not an existing or concurrently substituted user directory.
            st=root.lstat()
            if stat.S_ISDIR(st.st_mode) and (st.st_dev,st.st_ino)==(stage_stat.st_dev,stage_stat.st_ino):
                shutil.rmtree(root)
            raise
        installed_bytes=sum((root/name).stat().st_size for name in files)+(root/"share/cxc/sdk.json").stat().st_size
        print(json.dumps({"schema":"cxc.native-sdk-install.v1","accepted":True,"root":str(root),
            "driver":str(root/"bin/cxc"),"sysroot":str(root/"sysroot"),"archive":str(root/ARCHIVE),
            "headerFiles":len(HEADERS),"archiveMembers":len(members),"installedBytes":installed_bytes,
            "runtimeObjectBytes":sum(len(data) for _,data in members),"headerBytes":header_bytes,
            "archiveBytes":len(archive),"runtimeCompileElapsedNs":build_elapsed,"discovery":discovered},separators=(",",":")))
    finally:
        if not committed and stage.exists():shutil.rmtree(stage)

if __name__=="__main__":
    try:main()
    except (OSError,ValueError,KeyError,subprocess.SubprocessError) as error:
        print("native SDK installation: "+str(error),file=sys.stderr);sys.exit(2)
