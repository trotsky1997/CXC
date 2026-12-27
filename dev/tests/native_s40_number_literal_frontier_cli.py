#!/usr/bin/env python3
"""Actual original literal producer, after precise cfloat role reduction."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for key in ("compiler","source-root","prior","directory"):
    p.add_argument("--"+key,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True)
prior=a.prior.resolve(strict=True)
old=json.loads((prior/"observation.json").read_text())["orderedActions"]
assert [(x["name"],x["returnCode"]) for x in old]==[("token_kind",0),("number_literal",1)]
assert not (prior/"number_literal/actual.obj").exists()
assert (prior/"token_kind/actual.obj").stat().st_size==30496
assert "number_literal.cpp:4:2: include file not found" in (prior/"number_literal/stderr").read_text()
src=root/"dev/src/lex/number_literal.cpp"
source=src.read_text()
# Original compile-time tests are preserved verbatim apart from using
# the same real compiler-defined precision macro already used below.
assert "#include <cfloat>" not in source
assert "static_assert(sizeof(float) == 4 && sizeof(double) == 8" in source
assert "static_assert((__LDBL_MANT_DIG__ == 53 && sizeof(long double) == 8)" in source
assert "((__LDBL_MANT_DIG__ == 64 || __LDBL_MANT_DIG__ == 113) && sizeof(long double) == 16)" in source
assert source.count("#if __LDBL_MANT_DIG__")==2
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(k,None)
actions=[]
for name in ("number_literal","text_literal"):
    src=root/f"dev/src/lex/{name}.cpp"
    d=out/name;d.mkdir()
    argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
          "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
          "-O0","-fno-strict-aliasing","-I"+str(root/"dev/src"),
          "--typed-facts="+str(d/"typed.json"),"--dependency-facts="+str(d/"dependencies.json"),
          "--diagnostic-facts="+str(d/"diagnostics.json"),"-c",str(src),"-o",str(d/"actual.obj")]
    t=time.monotonic_ns()
    r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                      "-o",str(d/"compile.trace"),*argv],cwd=d,env=env,capture_output=True,timeout=120)
    dt=time.monotonic_ns()-t
    (d/"stdout").write_bytes(r.stdout);(d/"stderr").write_bytes(r.stderr)
    trace=(d/"compile.trace").read_text()
    obs={"name":name,"source":str(src),"sourceBytes":src.stat().st_size,"inventoryFlags":[],
         "argv":argv,"rc":r.returncode,"elapsedNs":dt,"linkActions":0,"targetActions":0,"strictClaim":False}
    actions.append(obs)
    (out/"observation.json").write_text(json.dumps({"actions":actions,"stopOnFirstRefusal":True},indent=2)+"\n")
    assert re.findall(r'execve\("([^"]+)"',trace)==[argv[0]] and "execveat(" not in trace and "connect(" not in trace
    if r.returncode:
        assert not (d/"actual.obj").exists()
        print(name,"actual refusal",r.returncode,r.stderr.decode(errors="replace"))
        break
    obj=d/"actual.obj"
    typed=json.loads((d/"typed.json").read_text());dep=json.loads((d/"dependencies.json").read_text())
    diag=json.loads((d/"diagnostics.json").read_text())
    assert typed["accepted"] and typed["safety"]=="ordinary-native" and dep["accepted"] and dep["complete"]
    assert diag["accepted"] and diag["complete"] and diag["diagnosticCount"]==0
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and dep["objectBytes"]==obj.stat().st_size
    raw=subprocess.run(["/usr/bin/readelf","-Ws",obj],check=True,capture_output=True,text=True).stdout
    (d/"physical-symbols.txt").write_text(raw)
    obs.update({"objectBytes":obj.stat().st_size,"typedWork":typed["work"],"lowering":typed["lowering"],
                "dependencyWork":{k:dep[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
                "namedPhysicalImports":re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)})
    required=(("ClassifyBitInt","ClassifyNumber") if name=="number_literal" else ("EvaluateCharacterLiteral",))
    for symbol in required:
        assert any(x["name"]==symbol and x["kind"]=="function" and x["defined"] for x in typed["entities"])
        assert any("FUNC" in line and "GLOBAL" in line and "UND" not in line and symbol in line for line in raw.splitlines())
    (out/"observation.json").write_text(json.dumps({"actions":actions,"stopOnFirstRefusal":True},indent=2)+"\n")
    print(name,"actual object accepted",obj.stat().st_size,dt)
print(json.dumps({"actions":actions,"stopOnFirstRefusal":True}))
