"""Non-executing discovery; then independently produce one advertised editor artifact."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser(); p.add_argument("--compiler",required=True,type=Path)
exe=str(p.parse_args().compiler.resolve())
with tempfile.TemporaryDirectory() as t:
    wd=Path(t)
    def run(*args):return subprocess.run([exe,*args],cwd=wd,capture_output=True,text=True)
    for args in [["capabilities","--help"],["help","capabilities"]]:
        r=run(*args); assert not r.returncode and "Usage: cxc capabilities" in r.stdout
    for args in [["--backend=native","--target=linux"],["--backend","native","--target","linux"]]:
        r=run("capabilities",*args,"--json"); assert not r.returncode,(r.stdout,r.stderr)
        facts=json.loads(r.stdout)
        assert facts["schema"]=="cxc.capabilities.v1" and facts["backendSelection"]["selected"]=="native"
        assert facts["targetSelection"]["status"]=="known" and facts["targetSelection"]["pointerBytes"]==8
        assert facts["moduleCompilation"]=={"batchCompile":False,"batchOrder":None,"objectLayout":None}
        assert not facts["executionObserved"] and facts["runtimeDeviceAvailability"]=="unknown"
        assert set(facts["emitKinds"])=={"ast","types","semantics","editor-facts","lowir"}
    for args in [["bad.cpp"],["--backend=gnu"],["--target=nonsense","--backend=native"],["-o","touched"],["--target="]]:
        r=run("capabilities",*args,"--json"); assert r.returncode==2 and json.loads(r.stdout)["schema"]=="cxc.error.v1",(args,r.stdout)
    assert not list(wd.iterdir())
    (wd/"unit.cpp").write_text("int answer() { return 42; }\n")
    r=run("emit","editor-facts","--backend=native","unit.cpp")
    assert r.returncode==0 and json.loads(r.stdout)["format"]==facts["facts"]["editor"]
print("native driver capabilities: selection, rejection, no execution, real editor facts")
