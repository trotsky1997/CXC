"""03.2: independently selected hosted C++29 proposals and actual earlier-dialect regressions."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--executor",type=Path)
a=p.parse_args(); root=Path(__file__).resolve().parents[2]; exe=str(a.compiler.resolve())
launch=[str(a.executor.resolve())] if a.executor else []
with tempfile.TemporaryDirectory() as tmp:
    wd=Path(tmp)
    def run(cmd,ok=True):
        r=subprocess.run([*launch,*map(str,cmd)],cwd=wd,capture_output=True,text=True,timeout=90)
        print(json.dumps({"argv":list(map(str,cmd)),"exit":r.returncode,"stderr":r.stderr}),flush=True)
        assert (r.returncode==0)==ok,(cmd,r.stderr)
        return r
    # Existing milestone examples are compiled directly, independently; no blanket --experimental.
    files=root/"sdk/tests/hosted"
    for name,feature,scope in (("reflect","reflection","object"),("match_basic","pattern-matching","exec"),("draft_enforced_contract_label","contracts","exec")):
        flags=["--backend=gcc","-std=c++29","--experimental="+feature]
        if feature=="contracts":flags+=["-fcontract-evaluation-semantic=ignore"]
        path=files/(name+".cpp");obj=name+".o"
        run([exe,*flags,"-c",path,"-o",obj]); assert (wd/obj).read_bytes()[:4]==b"\x7fELF"
        if scope=="exec":
            run([exe,*flags,obj,"-o",name]);run([wd/name])
        else:
            negative=wd/"wrong_count.cpp"; negative.write_text(path.read_text().replace("size()==2","size()==3"))
            r=run([exe,*flags,"-c",negative,"-o","wrong.o"],False)
            assert "static assertion failed" in r.stderr and not (wd/"wrong.o").exists()
    profiles=[("23","constexpr int f(int x){if consteval {return 42;} else {return x;}} static_assert(f(7)==42); int main(){return f(7)!=7;}"),
              ("26","template<unsigned I, class...T> using elem=T...[I]; static_assert(sizeof(elem<1,char,long>)==sizeof(long)); int main(){return 0;}")]
    for edition,source in profiles:
        src=wd/("reg"+edition+".cpp");src.write_text(source)
        run([exe,"--backend=gcc","-std=c++"+edition,src,"-o","reg"+edition]);run([wd/("reg"+edition)])
print("CXC_03_2_REAL_HOSTED_INDEPENDENT_29_AND_23_26_REGRESSIONS_PASS")
