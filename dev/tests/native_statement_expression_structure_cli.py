# SPDX-License-Identifier: Apache-2.0
"""S02 real compiler AST and syntax-error source location instrumentation only."""
import argparse, re, subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path)
    a=p.parse_args()
    with TemporaryDirectory() as tmp:
        d=a.directory.resolve() if a.directory else Path(tmp);d.mkdir(parents=True,exist_ok=True)
        profile=[a.compiler.resolve(),"emit","ast","--backend=native","--compile-device=cpu"]
        def run(name,standard,body,valid,detail=None,token=None):
            src=d/(name+".cpp");out=d/(name+".ast");src.write_text(body)
            r=subprocess.run([*map(str,profile),"-std="+standard,str(src),"-o",str(out)],capture_output=True,timeout=60)
            (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr)
            assert (r.returncode==0)==valid,(name,r.returncode,r.stdout,r.stderr)
            if valid:return out.read_text()
            assert not out.exists(),(name,out.read_bytes())
            if detail: assert detail.encode() in r.stderr,r.stderr
            match=re.search(rb":([0-9]+):([0-9]+):",r.stderr)
            assert match and int(match.group(1))==2,r.stderr
            column=int(match.group(2))
            if token:
                line=body.splitlines()[1]
                assert line[column-1:].startswith(token),(name,column,line,r.stderr)
            return ""
        body="""int f(int x) {
    for(using I=int; x; --x) {}
    if(using I=int; x) {}
    switch(x){case (1,2): break; default: break;}
    if ! consteval {return x[];} else {return x[1,2];}
}
"""
        ast=run("modern","c++23",body,True)
        assert ast.count("alias-declaration")==2 and "consteval negated" in ast
        assert ast.count("subscript-argument-list")==2 and "case-statement" in ast
        run("lambda-valid","c++23","void f(){\n auto l=[]() noexcept((true,false)){};\n}\n",True)
        for std in ("c++11","c++14","c++17","c++20"):
            run("for-"+std,std,"void f(){\n for(using I=int; ; ){}\n}",False,"requires C++23","using")
        for name,line,detail,token in [
            ("if-old","if(using I=int;true){}","requires C++23","using"),
            ("switch-old","switch(using I=int;0){}","requires C++23","using"),
            ("consteval-old","if consteval {}","requires C++23","if"),
        ]:
            run(name,"c++20","void f(){\n "+line+"\n}",False,detail,token)
        run("then-braces","c++23","void f(){\n if consteval return;\n}",False,"compound statement","return")
        run("else-braces","c++23","void f(){\n if ! consteval {} else return;\n}",False,"compound else statement","return")
        run("case-comma","c++23","void f(int x){\n switch(x){case 1,2: break;}\n}",False,None,",")
        run("case-assign","c++23","void f(int x){\n switch(x){case x=2: break;}\n}",False,None,"=")
        run("noexcept-comma","c++23","void f(){\n auto x=[]() noexcept(true,false){};\n}",False,None,",")
        run("empty-old","c++20","int f(int x){\n return x[];\n}",False,None,"]")
        print("S02 actual AST: alias and consteval edition gates, case/noexcept grammar, empty subscript and exact diagnostic source points PASS")
if __name__=="__main__":main()
