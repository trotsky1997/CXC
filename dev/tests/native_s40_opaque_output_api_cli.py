#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual output provider plus opaque outer role, no fake pointer proof."""
import argparse,json,os,re,resource,signal,subprocess,tempfile,time
from contextlib import nullcontext
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--installed-positive-only",action="store_true",
               help="matching installed output provider and two actual caller roles only")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=Path(__file__).resolve().parents[2];out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
fixture=root/"dev/tests/fixtures/native_opaque_output_api";runtime=root/"sdk/runtime";header=runtime/"include/cx"
if a.installed_positive_only:
    header=sdk/"sysroot/usr/lib/cxc/freestanding-output/include/cx"
    for name in ("native_output.hpp","native_output_api.hpp","native_assert.hpp"):
        assert (header/name).is_file()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(key,None)
actions={};start=time.monotonic_ns()
def save():(out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
def run(name,argv,rc=0,events="execve,execveat,connect",trap=False):
    argv=list(map(os.fspath,argv));trace=out/(name+".trace");before=time.monotonic_ns()
    result=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,"-o",str(trace),*argv],
                          cwd=out,env=env,capture_output=True,timeout=120,
                          preexec_fn=(lambda: resource.setrlimit(resource.RLIMIT_CORE,(0,0))) if trap else None)
    raw=trace.read_text()
    (out/(name+".stdout")).write_bytes(result.stdout);(out/(name+".stderr")).write_bytes(result.stderr)
    (out/(name+".exit")).write_text(str(result.returncode))
    actions[name]={"argv":argv,"rc":result.returncode,"elapsedNs":time.monotonic_ns()-before};save()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    if trap:assert result.returncode in (-signal.SIGILL,128+signal.SIGILL) and "SIGILL" in raw,(name,result.returncode,raw)
    else:assert result.returncode==rc,(name,result.stderr)
    return result,raw
# Direct precursor only: exact three source-header symlinks; no sysroot
# replacement. Matching installed mode uses no overlay or explicit
# provider object, only actual selected SDK headers/archive.
work_base=root.parent/"work";assert work_base.is_dir()
context=(nullcontext(None) if a.installed_positive_only else
         tempfile.TemporaryDirectory(prefix="opaque-output-src-",dir=work_base))
with context as tmp:
    include=[]
    if tmp is not None:
        overlay=Path(tmp);(overlay/"cx").mkdir()
        for name in ("native_output.hpp","native_output_api.hpp","native_assert.hpp"):
            (overlay/"cx"/name).symlink_to(header/name)
        include=["-I",overlay]
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
          "--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++",*include,
          "-I",root/"dev","-I",root/"dev/src","-O0"]
    # Match the actual installer's provider contract, not the ordinary
    # consumer's EH-enabled combined selection. The two real provider
    # headers are found by their source-relative includes, no overlay needed.
    provider_base=[driver,"--backend=native","--compile-device=cpu","--target=linux",
                   "-std=c++23","-ffreestanding","-fno-exceptions","--sysroot="+str(sdk/"sysroot"),
                   "--sdk-component=freestanding-stdio","-O0","-nostdinc","-nostdinc++"]
    def compile(name,source,strict=False,rc=0,provider_flags=False):
        obj=out/(name+".obj");dep=out/(name+".deps.json");typed=out/(name+".typed.json");safety=out/(name+".safety.jsonl")
        flags=(["--strict","--safety-report="+str(safety)] if strict else ["--typed-facts="+str(typed)])
        if rc==0:flags+=["--dependency-facts="+str(dep)]
        run(name,[*(provider_base if provider_flags else base),*flags,"-c",source,"-o",obj],rc)
        if strict:
            rows=[json.loads(s) for s in safety.read_text().splitlines()]
            summary=next(s for s in rows if s["kind"]=="summary")
            actions[name]["strict"]=rows
            if rc==1:assert not summary["accepted"] and not obj.exists();save();return obj,summary,set()
        else:
            t=json.loads(typed.read_text());assert t["accepted"] and t["safety"]=="ordinary-native"
            summary=t
        d=json.loads(dep.read_text());assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
        physical=set()
        for row in d["inputs"]:
            path=Path(row["path"]);actual=path.stat()
            assert (actual.st_dev,actual.st_ino,actual.st_size)==(row["device"],row["inode"],row["bytes"])
            physical.add(path.resolve(strict=True))
        assert source.resolve(strict=True) in physical and (header/"native_output_api.hpp").resolve(strict=True) in physical
        allowed={x.resolve(strict=True) for x in (header/"native_output_api.hpp",header/"native_output.hpp",header/"native_assert.hpp",runtime/"native_output.cpp")}
        if a.installed_positive_only:
            # Real cxc_platform includes its four source-owned descriptor
            # primitive inputs; not a fallback to source output headers.
            own_descriptor={runtime/"kernel.hpp",runtime/"native_descriptor_codes.hpp",
                            runtime/"native_descriptor_linux.hpp",runtime/"include/cx/checked_descriptor_result.hpp"}
            assert all(x in own_descriptor or x.is_relative_to(sdk/"sysroot") or x.is_relative_to(root/"dev") for x in physical)
            assert not any(x.is_relative_to(runtime) and x.name.startswith("native_output") for x in physical)
        else:
            assert all(x in allowed or x.is_relative_to(sdk/"sysroot") or x.is_relative_to(root/"dev") or x.is_relative_to(runtime) for x in physical)
        actions[name]["physicalInputs"]=sorted(map(str,physical));actions[name]["objectBytes"]=obj.stat().st_size;save()
        return obj,summary,physical
    provider_inputs=[]
    if not a.installed_positive_only:
        provider,_,deps=compile("provider",runtime/"native_output.cpp",provider_flags=True)
        assert (header/"native_output.hpp").resolve(strict=True) in deps
        symbols,_=run("provider-symbols",["/usr/bin/nm","--extern-only","--defined-only",provider])
        names={s.split()[-1] for s in symbols.stdout.decode().splitlines() if s.strip()}
        assert len(names)==24,names
        imports,_=run("provider-imports",["/usr/bin/nm","--undefined-only",provider])
        assert {s.split()[-1] for s in imports.stdout.decode().splitlines() if s.strip()}=={"cx_stdio_stdout","cx_stdio_stderr","fwrite","fflush"}
        # Every new export is real physical text and used in the direct gate.
        known={n for n in names if "output_good" in n or "output_write" in n or "output_signed_decimal" in n or "output_unsigned_decimal" in n or "output_flush" in n or "output_text" in n}
        assert len(known)==6,known
        actions["provider"]["exports"]=sorted(names);actions["provider"]["newExports"]=sorted(known);save()
        provider_inputs=[provider]
    caller,_,deps=compile("opaque-caller",fixture/"main.cpp")
    assert (root/"dev/cxc_platform.h").resolve(strict=True) in deps and (root/"dev/src/support/byte_output.h").resolve(strict=True) in deps
    assert not {"native_output.hpp","cstdio","mbstate.hpp","stdio_position.hpp"}&{x.name for x in deps},deps
    borrowed,_,deps=compile("borrowed-caller",fixture/"borrowed.cpp")
    assert (header/"native_output.hpp").resolve(strict=True) in deps
    app=out/"witness.app";link=out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,caller,borrowed,*provider_inputs,"-o",app])
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["sdkOutputMembersDecoded"]==1
    assert proof["sdkOutputMembersSelected"]==(1 if a.installed_positive_only else 0)
    if a.installed_positive_only:
        expected=sdk/"sysroot/usr/lib/cxc/freestanding-output/libcxrt-output.a"
        assert Path(proof["sdkOutputArchive"]).resolve(strict=True)==expected.resolve(strict=True)
    actions["internal-link"]["proof"]=proof;save()
    result,raw=run("target",[app],42,"execve,execveat,connect,openat,close,read,write,mmap,munmap")
    assert result.stdout==b"opaque:-9223372036854775808 18446744073709551615\nA\x00\xff\n"
    assert result.stderr==b"cxc: A\x00\xff\n" and (out/"owned.bin").read_bytes()==b"B-17 42"
    maps={};mappings=unmaps=0
    for line in raw.splitlines():
        m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
        if m:
            assert m[2] not in maps;maps[m[2]]=int(m[1]);mappings+=1
        m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
        if m:
            assert maps.pop(m[1])==int(m[2]);unmaps+=1
    assert not maps and mappings==unmaps and mappings>0
    actions["target"]["ownerMaps"]=mappings;actions["target"]["ownerReleases"]=unmaps;save()
    if a.installed_positive_only:
        actions["scope"]="matching-installed-opaque-output-positive"
        actions["directProviderCompile"]=None;actions["assertionTrap"]=None;actions["strictControls"]=None
        actions["elapsedNs"]=time.monotonic_ns()-start;save()
        print("S40 actual selected output provider + two caller roles PASS")
        raise SystemExit(0)
    trap,_,deps=compile("assert-role",fixture/"assert_role.cpp")
    assert (header/"native_assert.hpp").resolve(strict=True) in deps
    assert not {"native_output.hpp","stdio.hpp","cstdio"}&{x.name for x in deps}
    trapapp=out/"assert.app";traplink=out/"assert-link.json"
    run("assert-link",[*base,"--linker=cxclinker","--link-facts",traplink,trap,provider,"-o",trapapp])
    ap=json.loads(traplink.read_text())["proof"];assert ap["accepted"] and ap["validatedImage"] and ap["sdkOutputMembersSelected"]==0
    actions["assert-link"]["proof"]=ap;save()
    failed,raw=run("assert-target",[trapapp],trap=True,events="execve,execveat,connect,write")
    assert failed.stdout==b"" and failed.stderr==b"assertion failed: x at task.cpp:42 in probe\n"
    # Same actual API header is inert under Strict; unlike ordinary caller,
    # there is no borrowed reference, storage, or actual provider demand.
    strict,s,deps=compile("strict-declarations",fixture/"strict.cpp",True)
    assert s["accepted"] and s["sdkInertOpaqueForwardChecks"]==1 and s["sdkInertOpaqueDemandChecks"]>=1
    assert s["objectLayoutChecks"]==s["objectMemoryRegions"]==0
    assert not {"native_output.hpp","stdio.hpp","cstdio"}&{x.name for x in deps}
    strictapp=out/"strict.app";strictlink=out/"strict-link.json"
    run("strict-link",[*base,"--linker=cxclinker","--link-facts",strictlink,strict,"-o",strictapp])
    sp=json.loads(strictlink.read_text())["proof"];assert sp["accepted"] and sp["validatedImage"] and sp["sdkOutputMembersSelected"]==0
    actions["strict-link"]["proof"]=sp;save()
    run("strict-target",[strictapp],42)
    _,s,_=compile("strict-runtime-refusal",fixture/"runtime_refusal.cpp",True,1)
    assert any(x.get("code")=="CXN0001" and "runtime function demand involving an inert opaque record" in x.get("message","") for x in actions["strict-runtime-refusal"]["strict"])
actions["elapsedNs"]=time.monotonic_ns()-start;save()
print("S40 actual provider physical exports + opaque outer role and Strict identity PASS")
