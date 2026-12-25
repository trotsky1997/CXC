"""Trace compiler-produced native ELF + link/runtime; a mismatched written argument must be rejected."""
import argparse,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--compiler",type=Path,required=True);p.add_argument("--host-cxx",default="g++")
a=p.parse_args()
source=Path(__file__).parent/"fixtures"/"explicit-object-args"/"unit.cpp"
cxc=[str(a.compiler.resolve()),"--backend=native","-std=c++23"]
with tempfile.TemporaryDirectory() as t:
    d=Path(t)
    def run(cmd,success=True):
        r=subprocess.run(cmd,cwd=d,capture_output=True,text=True,timeout=60)
        print(" ".join(map(str,cmd)),r.returncode,r.stderr,flush=True)
        assert (r.returncode==0)==success,r.stderr
        return r
    run([*cxc,"-c",str(source.resolve()),"-o","unit.o"])
    assert (d/"unit.o").read_bytes()[:4]==b"\x7fELF"
    (d/"main.cpp").write_text('extern "C" int receiver_probe(int); int main(){return receiver_probe(13)==35?0:1;}\n')
    run([a.host_cxx,"main.cpp","unit.o","-o","probe"]);run([d/"probe"])
    for expression in ("Accumulator{1}.add()", "Accumulator{1}.add(1,2)", "Accumulator{1}.add((void*)0)"):
        (d/"bad.cpp").write_text(source.read_text()+"\nint fail(){return "+expression+";}\n")
        run([*cxc,"-c","bad.cpp","-o","bad.o"],False);assert not (d/"bad.o").exists()
