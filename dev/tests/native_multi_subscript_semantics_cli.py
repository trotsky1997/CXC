# SPDX-License-Identifier: Apache-2.0
"""Real C++23 multi-index overload selection, object sequencing and native ABI."""
import argparse
from pathlib import Path
import json
import subprocess
from tempfile import TemporaryDirectory

SOURCE = r"""
struct Grid {
    int cell;
    constexpr int& operator[](int x,int y) { cell += x * 10 + y; return cell; }
    constexpr int operator[](long x,long y) const { return x+y+90; }
};
struct Index {
    static constexpr int operator[](int x,int y,int z) { return x*100+y*10+z; }
};
constexpr Index make(int& order) { order = 1; return {}; }
constexpr int index(int& order,int bit,int n) {
    if (!(order&1) || (order&bit)) return -100;
    order |= bit;
    return n;
}
constexpr bool checked(){
    Grid a{5};
    a[2,3] += 7;
    const Grid b{5};
    int order=0;
    return a.cell==35 && b[2L,3L]==95 &&
        make(order)[index(order,2,1),index(order,4,2),index(order,8,3)]==123 &&
        order==15;
}
static_assert(checked());
extern "C" int test_multi(int x) {
    Grid a{1}; a[x,2] += 3;
    int order=0;
    int n=make(order)[index(order,2,x),index(order,4,2),index(order,8,3)];
    return a.cell==x*10+6 && n==x*100+23 && order==15 ? 0 : 1;
}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--elf-host-linker",type=Path,required=True)
    p.add_argument("--directory",type=Path)
    a=p.parse_args()
    with TemporaryDirectory() as temp:
        root=a.directory.resolve() if a.directory else Path(temp)
        root.mkdir(parents=True,exist_ok=True)
        profile=[str(a.compiler.resolve()),"--backend=native","--compile-device=cpu","-std=c++23"]
        def run(cmd, key, ok=True):
            result=subprocess.run(list(map(str,cmd)),capture_output=True,timeout=90)
            (root/(key+".stdout")).write_bytes(result.stdout)
            (root/(key+".stderr")).write_bytes(result.stderr)
            assert (result.returncode==0)==ok,(key,result.returncode,result.stderr.decode(errors="replace"))
            return result
        source=root/"multi.cpp"; source.write_text(SOURCE)
        obj=root/"multi.o"; facts=root/"facts.json"
        run(profile+["-c",source,"-o",obj,"--compile-facts",facts],"native")
        assert obj.read_bytes()[:4]==b"\x7fELF"
        report=json.loads(facts.read_text())
        assert report["factsSchema"]=="cxc.lowir-facts.v1"
        functions=report["functions"]
        expected={ "_ZN4GridixEii", "_ZN5IndexixEiii" }
        symbols={f["symbol"] for f in functions if f["objectName"] in expected}
        assert len(symbols)==2,functions
        calls=report["interproceduralEffects"]["calls"]
        runtime, = [f["symbol"] for f in functions if f["objectName"]=="test_multi"]
        assert {c["callee"] for c in calls if c.get("caller")==runtime and c.get("callee") in symbols}==symbols, calls
        harness=root/"harness.cpp"
        harness.write_text('extern "C" int test_multi(int); int main(){return test_multi(7)||test_multi(1);}\n')
        exe=root/"multi"
        run([a.elf_host_linker,harness,obj,"-o",exe],"link");run([exe],"run")
        for name,body,needle in (
            ("pointer","int f(int*p){return p[1,2];}","requires a class object"),
            ("arity","struct S{int operator[](int,int);};int f(S x){return x[1,2,3];}","no viable multi-argument"),
            ("conversion","struct S{int operator[](int*,int);};int f(S x){return x[1,2];}","no viable multi-argument"),
            ("ambiguous","struct S{int operator[](long,int);int operator[](int,long);};int f(S x){return x[1,2];}","ambiguous overloaded operator"),
        ):
            bad=root/(name+".cpp"); bad.write_text(body)
            result=run(profile+["-fsyntax-only",bad],name,False)
            assert needle.encode() in result.stderr,result.stderr
        print("multi-index native ABI, constexpr, LowIR call identity and negative diagnostics PASS")
if __name__=="__main__": main()
