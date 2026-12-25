"""Stage 1 compiler half: compile and run the actual CX <print> example. Not a CX CLI self-host claim."""
import argparse,json,subprocess,tempfile
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument("--cx-root",type=Path,required=True)
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--executor",type=Path)
args=p.parse_args()
compiler=str(args.compiler.resolve())
source=(args.cx_root/"examples/hello.cpp").resolve(strict=True)
env=[str(args.executor.resolve())] if args.executor else []
with tempfile.TemporaryDirectory(prefix="stage1-hello-") as d:
    wd=Path(d)
    def call(argv):
        x=subprocess.run([*env,*map(str,argv)],cwd=wd,text=True,capture_output=True,timeout=90)
        print(json.dumps(dict(argv=list(map(str,argv)),exit=x.returncode,stdout=x.stdout,stderr=x.stderr)),flush=True)
        assert not x.returncode,x.stderr or x.stdout
        return x
    cap=json.loads(call([compiler,"capabilities","--backend=gcc","--json"]).stdout)
    assert cap["schema"]=="cxc.capabilities.v1" and cap["backendSelection"]["selected"]=="gcc"
    call([compiler,"--backend=gcc","-std=c++23","-c",source,"-o","hello.o"])
    assert (wd/"hello.o").read_bytes()[:4]==b"\x7fELF"
    call([compiler,"--backend=gcc","hello.o","-o","hello"])
    assert (wd/"hello").read_bytes()[:4]==b"\x7fELF"
    assert call([wd/"hello"]).stdout=="Hello from CX!\n"
print("STAGE1_REAL_CX_HELLO_CURRENT_CXC_PASS")
