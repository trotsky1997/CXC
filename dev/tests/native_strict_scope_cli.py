# SPDX-License-Identifier: Apache-2.0
"""Actual Native Strict scalar-scope contract; no hosted fallback or unsafe execution."""
import argparse,json,subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path);p.add_argument("--directory",type=Path)
    a=p.parse_args()
    samples=Path(__file__).resolve().parent/"fixtures/native_strict_scope"
    with TemporaryDirectory() as temp:
        d=a.directory.resolve() if a.directory else Path(temp);d.mkdir(parents=True,exist_ok=True)
        profile=[a.compiler.resolve(),"--backend=native","--compile-device=cpu","-std=c++23"]
        observations={}
        def run(name,expected=None,line=None,presumed_file=None):
            src=d/(name+".cpp");src.write_bytes((samples/src.name).read_bytes())
            report=d/(name+".jsonl");report.unlink(missing_ok=True)
            exe=d/name;exe.unlink(missing_ok=True)
            obj=d/(name+".o");obj.unlink(missing_ok=True)
            cmd=[*map(str,profile),"--strict","--safety-report="+str(report),str(src)]
            # Native Strict admits one actual source object. Linking the
            # admitted object uses the ordinary Native linker, not a hosted
            # source compiler or a different safety frontend.
            cmd.extend(["-c","-o",str(obj)] if expected is None else ["-fsyntax-only"])
            r=subprocess.run(cmd,cwd=d,capture_output=True,timeout=60)
            (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr)
            assert report.is_file(),(name,r.returncode,r.stderr)
            events=[json.loads(row) for row in report.read_bytes().splitlines()]
            policy=next(e for e in events if e["kind"]=="policy")
            summary=next(e for e in reversed(events) if e["kind"]=="summary")
            assert policy["mode"]==1 and policy["backend"]=="native" and policy["scope"]=="native-scalar-scope-v1" and policy["fullStrict"] is False,policy
            diagnostics=[e for e in events if e["kind"]=="diagnostic"]
            if expected is None:
                assert r.returncode==0 and summary["errors"]==0 and summary["unsafe"]==0 and summary["accepted"],(r.stderr,summary)
                assert summary["functions"]>0 and summary["initializedFunctions"]>0,summary
                assert obj.read_bytes()[:4]==b"\x7fELF"
                linked=subprocess.run([*map(str,profile),str(obj),"-o",str(exe)],cwd=d,capture_output=True,timeout=60)
                (d/(name+".link.stdout")).write_bytes(linked.stdout);(d/(name+".link.stderr")).write_bytes(linked.stderr)
                assert linked.returncode==0 and exe.read_bytes()[:4]==b"\x7fELF",(name,linked.stderr)
                actual=subprocess.run([str(exe)],cwd=d,capture_output=True,timeout=20)
                (d/(name+".run.stdout")).write_bytes(actual.stdout);(d/(name+".run.stderr")).write_bytes(actual.stderr)
                assert actual.returncode==0,(name,actual.returncode)
            else:
                assert r.returncode!=0 and not summary["accepted"] and not exe.exists() and not obj.exists(),(name,r.returncode,summary)
                found=[e for e in diagnostics if e.get("code")==expected and
                       Path(e.get("file","")).name==(presumed_file or src.name) and e.get("line")==line]
                assert found,(name,diagnostics,r.stderr)
            observations[name]={"policy":policy,"summary":summary,"diagnostics":diagnostics}
        # Safe normal native control runs the exact ordinary same-TU source.
        for name in ("positive","readonly-local"):
            src=samples/(name+".cpp");ordinary=d/("ordinary-"+name)
            normal=subprocess.run([*map(str,profile),str(src),"-o",str(ordinary)],capture_output=True,timeout=60)
            (d/(name+".ordinary.stderr")).write_bytes(normal.stderr)
            assert normal.returncode==0 and ordinary.read_bytes()[:4]==b"\x7fELF",normal.stderr
            assert subprocess.run([str(ordinary)],capture_output=True,timeout=20).returncode==0
        run("positive")
        # The typed immutable local view has a known lexical owner, but
        # the actual independent LowIR initialization proof still rejects
        # this address-taken alias. Retain that real fail-closed boundary.
        run("readonly-local","CXN0001",4)
        for name,code,line in [
            ("local-escape","CX2004",4),("alias-escape","CX2004",5),
            ("temp-escape","CX2004",3),("param-escape","CX2004",3),
            ("unknown-reference","CXN0001",3),("arithmetic","CXN0001",3),
            ("external","CXN0001",4),("recurse","CXN0001",3),
            ("fallthrough","CXN0001",2),
            ("uninitialized","CXN1003",4),
        ]:run(name,code,line)
        run("spoof-builtin","CXN0001",17,"<built-in>")
        (d/"observations.json").write_text(json.dumps(observations,indent=2))
        print("actual Native Strict typed scalar scopes, proven reference escapes and independent initialization PASS")
if __name__=="__main__":main()
