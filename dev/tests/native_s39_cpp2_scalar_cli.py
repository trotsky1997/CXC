#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real built-in Native Cpp2, no external generated source or compiler."""
import argparse,json,subprocess,time,tempfile
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--sysroot",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--sdk-component",choices=("freestanding-runtime",))
    a=p.parse_args();c=a.compiler.resolve(strict=True);e=a.directory.resolve();e.mkdir(parents=True,exist_ok=True)
    base=[str(c),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(a.sysroot.resolve(strict=True))]
    if a.sdk_component:
        base.extend(["--sdk-component="+a.sdk_component,"-ffreestanding","-nostdinc","-nostdinc++"])
    observed={}
    with tempfile.TemporaryDirectory(dir=e,prefix="cpp2-") as w:
        d=Path(w)
        def run(label,args,rc=0):
            t=time.monotonic_ns();r=subprocess.run(list(map(str,args)),cwd=d,capture_output=True,timeout=60)
            observed[label]={"rc":r.returncode,"elapsed_ns":time.monotonic_ns()-t}
            (e/(label+".stdout")).write_bytes(r.stdout);(e/(label+".stderr")).write_bytes(r.stderr)
            assert r.returncode==rc,(label,r.returncode,r.stderr,r.stdout)
            return r
        src=d/"sample.cpp2";obj=d/"sample.obj";facts=d/"cpp2.json";dep=d/"dependency.json";safety=d/"safety.jsonl"
        diagnostic=d/"diagnostic.json";make_dep=d/"actual.d"
        valid="pick: (x: int) -> int = { if (x == 7) { return 42; } return 17; }\nmain: () -> int = { result: int = pick(7); return result; }\n"
        src.write_text(valid)
        common=[*base,"--strict","--cpp2-facts="+str(facts),"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diagnostic),"--safety-report="+str(safety),"-MD","-MF",make_dep,"-MT","sample","-c",src,"-o",obj]
        run("compile",common)
        f=json.loads(facts.read_text());ds=json.loads(dep.read_text());rows=[json.loads(x) for x in safety.read_text().splitlines()]
        s=next(x for x in rows if x["kind"]=="summary")
        assert f["schema"]=="cxc.native-cpp2.v1" and f["scope"]=="native-cpp2-scalar-v1" and f["accepted"] and f["strict"]
        assert f["source"]==str(src) and f["sourceBytes"]==len(valid) and f["object"]==str(obj) and f["objectBytes"]==obj.stat().st_size
        assert f["functions"]==2 and f["parameters"]==1 and f["statements"]==5 and f["exactMappedTokens"]<=f["tokens"]
        assert f["mappedCopiedBytes"]+f["mappedAnchoredBytes"]+f["unmappedBytes"]==f["generatedBytes"] and f["mapPointQueries"]>0
        assert ds["complete"] and ds["cacheable"] and ds["inputBytes"]==len(valid) and [x["path"] for x in ds["inputs"]]==[str(src)] and ds["includeProbes"]==[]
        assert str(src) in make_dep.read_text() and ".cpp " not in make_dep.read_text()
        assert s["accepted"] and all(s[k] for k in ("validatedABI","validatedLowIR","validatedMachine","validatedObject"))
        observed["compile"].update(facts=f,dependencies=ds,summary=s)
        exe=d/"sample.exe";link=d/"link.json"
        run("link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe])
        proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedImage"]
        observed["link"]["proof"]=proof;run("execute",[exe],42)
        keep=(obj.read_bytes(),facts.read_bytes(),dep.read_bytes())
        invalid=[("directive","#line 900\n"+valid,"unsupported Cpp2 source token"),
                 ("compound","main: () -> int = ++x;\n","unsupported Cpp2 compound token"),
                 ("out","main: (out x: int) -> int = x;\n","expected supported Cpp2 identifier"),
                 ("partial","main: () -> int = { x: int; return x; }\n","unexpected Cpp2 token"),
                 ("function-budget","".join(f"f{i}: () -> int = 1;\n" for i in range(257)),"Cpp2 function budget exceeded")]
        for label,contents,message in invalid:
            src.write_text(contents)
            r=run(label,common,1);assert message.encode() in r.stderr and str(src).encode() in r.stderr,(label,r.stderr)
            assert (obj.read_bytes(),facts.read_bytes(),dep.read_bytes())==keep
            observed[label]["message"]=r.stderr.decode()
        src.write_text(valid)
        run("external-preprocessor",[*common,"-Dpick=other"],1)
        assert (obj.read_bytes(),facts.read_bytes(),dep.read_bytes())==keep
    (e/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_S39_CPP2_SCALAR_PASS",len(observed))
if __name__=="__main__":main()
