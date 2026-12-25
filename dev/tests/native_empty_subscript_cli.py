# SPDX-License-Identifier: Apache-2.0
"""Check empty C++23 member subscripts with real constexpr and native ELF."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

BODY=r"""
struct Empty { constexpr int operator[]() const {return 42;} };
struct Static { static constexpr int operator[]() {return 17;} };
constexpr Static receive(int& x){++x;return {};}
constexpr bool check(){int count=0; return Empty{}[]==42 && receive(count)[]==17 && count==1;}
static_assert(check());
template<class T> constexpr int f(T x){return x[];}
static_assert(f(Empty{})==42);
extern "C" int verify(){int count=0;return Empty{}[]+receive(count)[]==59 && count==1?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--compiler",required=True,type=Path);p.add_argument("--elf-host-linker",required=True,type=Path);p.add_argument("--directory",type=Path);a=p.parse_args()
    with TemporaryDirectory() as temp:
        d=a.directory.resolve() if a.directory else Path(temp);d.mkdir(parents=True,exist_ok=True)
        profile=[a.compiler.resolve(),"--backend=native","--compile-device=cpu"]
        def run(name,cmd,good=True):
            p=subprocess.run(list(map(str,cmd)),capture_output=True,timeout=90)
            (d/(name+".stderr")).write_bytes(p.stderr);(d/(name+".stdout")).write_bytes(p.stdout)
            assert (p.returncode==0)==good,(name,p.returncode,p.stderr);return p
        src=d/"empty.cpp";src.write_text(BODY)
        ast=d/"ast.txt";run("ast",[profile[0],"emit","ast",*profile[1:],"-std=c++23",src,"-o",ast])
        assert "subscript-argument-list" in ast.read_text()
        obj=d/"empty.o";run("native",profile+["-std=c++23","-c",src,"-o",obj])
        assert obj.read_bytes()[:4]==b"\x7fELF"
        harness=d/"host.cpp";harness.write_text('extern "C" int verify(); int main(){return verify();}')
        exe=d/"empty";run("link",[a.elf_host_linker,harness,obj,"-o",exe]);run("execute",[exe])
        for name,standard,body,needle in (
            ("old","c++20","struct S{int operator[](int);};int f(S s){return s[];}",None),
            ("pointer","c++23","int f(int*p){return p[];}","empty subscript requires a class object"),
            ("arity","c++23","struct S{int operator[](int);};int f(S s){return s[];}","no viable empty subscript operator"),
        ):
            bad=d/(name+".cpp");bad.write_text(body)
            result=run(name,profile+["-std="+standard,"-fsyntax-only",bad],False)
            if needle:assert needle.encode() in result.stderr,result.stderr
        print("empty C++23 subscript real AST, constexpr, template, ELF and negative diagnostics PASS")
if __name__=="__main__":main()
