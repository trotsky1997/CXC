# SPDX-License-Identifier: Apache-2.0
"""Exercise mixed static/non-static member subscript candidate ranking."""
import argparse
from pathlib import Path
import subprocess
import json
from tempfile import TemporaryDirectory

BODY=r"""
struct Select{
    static constexpr int operator[](int i){return i+10;}
    constexpr int operator[](long i) const{return int(i)+20;}
    static constexpr int operator[](int i,int j){return i+j+30;}
    constexpr int operator[](long i,long j) const{return int(i+j)+40;}
    constexpr int operator[](char i,char j){return int(i+j)+50;}
    constexpr int operator[](char i,char j) const{return int(i+j)+60;}
};
constexpr bool check(){
    Select x{}; const Select y{};
    return x[1]==11 && x[1L]==21 && x[1,2]==33 && x[1L,2L]==43 &&
        x['a','b']==245 && y['a','b']==255;
}
static_assert(check());
extern "C" int verify(int n){
    Select x{}; const Select y{};
    return x[n]==n+10 && x[long(n)]==n+20 && x[n,2]==n+32 &&
        x[long(n),2L]==n+42 && x['a','b']==245 && y['a','b']==255 ? 0:1;
}
"""

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",required=True,type=Path)
    parser.add_argument("--elf-host-linker",required=True,type=Path)
    parser.add_argument("--directory",type=Path)
    a=parser.parse_args()
    with TemporaryDirectory() as temp:
        d=a.directory.resolve() if a.directory else Path(temp)
        d.mkdir(parents=True,exist_ok=True)
        base=[a.compiler.resolve(),"--backend=native","--compile-device=cpu","-std=c++23"]
        def run(name,cmd,ok=True):
            p=subprocess.run(list(map(str,cmd)),capture_output=True,timeout=90)
            (d/(name+".stderr")).write_bytes(p.stderr)
            (d/(name+".stdout")).write_bytes(p.stdout)
            assert (p.returncode==0)==ok,(name,p.returncode,p.stderr)
            return p
        src=d/"mixed.cpp";src.write_text(BODY)
        obj=d/"mixed.o";facts=d/"facts.json"
        run("native",base+["-c",src,"-o",obj,"--compile-facts",facts])
        assert obj.read_bytes()[:4]==b"\x7fELF"
        report=json.loads(facts.read_text())
        functions={f["objectName"]:f["symbol"] for f in report["functions"]}
        names={"_ZN6SelectixEi","_ZNK6SelectixEl","_ZN6SelectixEii","_ZNK6SelectixEll",
               "_ZN6SelectixEcc","_ZNK6SelectixEcc"}
        assert names<=functions.keys(),functions
        calls=report["interproceduralEffects"]["calls"]
        targets={e.get("callee") for e in calls if e.get("caller")==functions["verify"]}
        assert {functions[n] for n in names}<=targets,calls
        main_source=d/"main.cpp"
        main_source.write_text('extern "C" int verify(int); int main(){return verify(2)||verify(3);}\n')
        exe=d/"mixed";run("link",[a.elf_host_linker,main_source,obj,"-o",exe]);run("execute",[exe])
        for name,body,needle in [
            ("tie",'struct Q{static int operator[](int,long);int operator[](long,int);};int f(Q q){return q[1,2];}',"ambiguous overloaded operator"),
            ("cv",'struct Q{static int operator[](long,long);int operator[](int,int);};int f(const Q q){return q[1,2];}',None),
        ]:
            source=d/(name+".cpp");source.write_text(body)
            p=run(name,base+["-fsyntax-only",source],needle is None)
            if needle: assert needle.encode() in p.stderr,p.stderr
        print("mixed member subscript ranking, receiver cv, real native ELF/LowIR and diagnostic PASS")
if __name__=="__main__":main()
