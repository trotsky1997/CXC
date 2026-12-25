"""Observe one real GNU-hosted batch and isolated implementation-unit recompilation."""
import argparse, json, os, subprocess, tempfile
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--executor",type=Path,help="optional environment wrapper for compiler and emitted binaries")
args=p.parse_args()
exe=str(args.compiler.resolve())
launch=[str(args.executor.resolve())] if args.executor else []
with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    def run(*args,ok=True):
        r=subprocess.run([*launch,exe,"--backend=gcc","-std=c++23",*args],cwd=root,capture_output=True,text=True,timeout=60)
        print(json.dumps({"argv":[exe,"--backend=gcc","-std=c++23",*args],"exit":r.returncode,"stderr":r.stderr}),flush=True)
        assert (r.returncode==0)==ok,r.stderr
        return r
    cap=subprocess.run([*launch,exe,"capabilities","--backend=gcc","--json"],cwd=root,capture_output=True,text=True)
    assert not cap.returncode and json.loads(cap.stdout)["moduleCompilation"]=={
        "batchCompile": True, "batchOrder": "dependency-first", "objectLayout":"per-unit"},cap
    sources={"part.cpp":"export module calc:base;\nexport int base(){return 40;}\n",
             "api.cpp":"export module calc;\nexport import :base;\nexport int delta();\n",
             "impl.cpp":"module calc;\nint delta(){return 2;}\n",
             "main.cpp":"import calc;\nint main(){return base()+delta();}\n"}
    for name,text in sources.items(): (root/name).write_text(text)
    run("-fmodules","-c",*sources)
    objs=[n.replace(".cpp",".o") for n in sources]
    assert all((root/n).read_bytes()[:4]==b"\x7fELF" for n in objs)
    bmis=list((root/"gcm.cache").rglob("*.gcm"))
    assert len(bmis)==2 and all(p.stat().st_size for p in bmis),bmis
    run(*objs,"-o","program")
    assert subprocess.run([*launch,root/"program"],cwd=root).returncode==42
    tracked=[root/n for n in objs if n!="impl.o"]+bmis
    def state(p):
        s=p.stat();return (s.st_ino,s.st_mtime_ns,s.st_size)
    before={p:state(p) for p in tracked}
    (root/"impl.cpp").write_text("module calc;\nint delta(){return 3;}\n")
    run("-fmodules","-c","impl.cpp")
    assert before=={p:state(p) for p in tracked}, "unrelated object or BMI rewritten"
    run(*objs,"-o","program")
    assert subprocess.run([*launch,root/"program"],cwd=root).returncode==43
    for n in ("first","second"):
        (root/n).mkdir();(root/n/"ambig.cpp").write_text("int "+n+"();\n")
    out=root/"ambig.o";out.write_bytes(b"unchanged")
    fail=run("-fmodules","-c","first/ambig.cpp","second/ambig.cpp",ok=False)
    assert "ambig.o" in fail.stderr and out.read_bytes()==b"unchanged"
print("hosted module batch: 4 separate ELF units, 2 CMIs, cold 42 / isolated edit 43, collision preserved")
