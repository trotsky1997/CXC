# SPDX-License-Identifier: Apache-2.0
"""Real S02 AST nested-construct budget and operation counts; no timing baseline."""
import argparse,re,subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path);p.add_argument("--directory",type=Path)
    a=p.parse_args()
    # Linux/WSL POSIX stack budget. The driver must reject on its own guard,
    # not be killed, crash, or publish a partial AST. This only parses text.
    import resource
    def stack_limit():
        current,hard=resource.getrlimit(resource.RLIMIT_STACK)
        cap=2*1024*1024
        if current!=resource.RLIM_INFINITY:cap=min(cap,current)
        resource.setrlimit(resource.RLIMIT_STACK,(cap,hard))
    with TemporaryDirectory() as temp:
        d=a.directory.resolve() if a.directory else Path(temp);d.mkdir(parents=True,exist_ok=True)
        profile=[a.compiler.resolve(),"emit","ast","--backend=native","--compile-device=cpu","-std=c++23","--stats"]
        observations={}
        for name,keyword,marker in (("yield","co_yield ","coroutine-operation"),("assign","a=","assignment-expression")):
            for size in (32,96,16384):
                src=d/(f"{name}-{size}.cpp");out=d/(f"{name}-{size}.ast")
                if out.exists():out.unlink()
                body="void f(int a){\n  "+keyword*size+"1;\n}\n"
                src.write_text(body)
                r=subprocess.run([*map(str,profile),str(src),"-o",str(out)],capture_output=True,preexec_fn=stack_limit,timeout=40)
                (d/(src.stem+".stdout")).write_bytes(r.stdout);(d/(src.stem+".stderr")).write_bytes(r.stderr)
                text=r.stderr.decode(errors="replace")
                if size==16384:
                    assert 0<r.returncode<128,(name,r.returncode,text)
                    assert not out.exists(),(name,"failed AST was published")
                    assert "constructs nested too deeply" in text,text
                    match=re.search(r":2:(\d+): constructs nested too deeply",text)
                    assert match,text
                    col=int(match.group(1));assert 3<=col<=len(body.splitlines()[1]),(col,text)
                    observations[src.stem]={"exit":r.returncode,"line":2,"column":col,"published":False}
                    continue
                assert r.returncode==0,(name,size,r.returncode,text)
                ast=out.read_text()
                assert ast.count(marker)==size,(name,size,ast[:500])
                rows=[line for line in text.splitlines() if line.startswith("cppgm stats ")]
                assert len(rows)==1,text
                fields=dict(part.split("=",1) for part in rows[0].rsplit(": ",1)[1].split())
                # The actual preprocessing counter includes the predefinition input.
                # Count the physical fixture separately; do not conflate it with
                # the total byte volume consumed by all preprocessing sources.
                assert int(fields["source_bytes"])>=src.stat().st_size,fields
                assert int(fields["tokens"])>=size and int(fields["peak_nesting"])>=size,fields
                assert int(fields["syntax_arena_bytes"])>0,fields
                observations[src.stem]={"exit":0,"nodes":size,"tokens":int(fields["tokens"]),
                    "peak_nesting":int(fields["peak_nesting"]),"source_bytes":int(fields["source_bytes"]),
                    "physical_fixture_bytes":src.stat().st_size}
        import json
        (d/"observations.json").write_text(json.dumps(observations,indent=2))
        print("S02-r2 actual expression right-recursion stack guards and AST operation counts PASS")
if __name__=="__main__":main()
