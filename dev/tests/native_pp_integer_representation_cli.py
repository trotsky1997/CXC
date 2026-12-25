"""PA3/PA4 controlling-expression representation, actual preprocessing and program execution."""
import argparse
import re
import subprocess
import tempfile
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--elf-host-linker",type=Path,required=True)
a=p.parse_args()
profile=[a.compiler.resolve(),"--backend=native","--compile-device=cpu","--target=linux","-std=c++23"]
fixture=Path(__file__).resolve().parent/"fixtures/pp_integer_representation/unit.cpp"
with tempfile.TemporaryDirectory() as work:
    d=Path(work)
    def run(*argv):
        return subprocess.run(argv,cwd=d,capture_output=True,text=True,timeout=60)
    pp=run(*profile,"-E","-P",fixture)
    assert pp.returncode==0 and re.search(r"return\s+42\s*\*\s*1",pp.stdout),(pp.stdout,pp.stderr)
    obj=d/"contract.o"
    r=run(*profile,"-c",fixture,"-o",obj);assert r.returncode==0,r.stderr
    (d/"main.cpp").write_text('extern "C" int pp_contract(); int main(){return pp_contract()!=42;}')
    r=run(a.elf_host_linker.resolve(),d/"main.cpp",obj,"-o",d/"run");assert r.returncode==0,r.stderr
    r=run(d/"run");assert r.returncode==0,r.stderr
    invalid=(
        "1/0",
        "9223372036854775807 + 1",
        "(-9223372036854775807 - 1) / -1",
        "1 << 64",
        "0 && (1 + )", # syntax still required in unselected branch
        "1 ? 0 : 18446744073709551616u", # lexical range still required
    )
    for i,expr in enumerate(invalid):
        bad=d/f"bad{i}.cpp";bad.write_text("#if "+expr+"\nint invalid;\n#endif\n")
        artifact=d/f"bad{i}.o"
        r=run(*profile,"-c",bad,"-o",artifact)
        assert r.returncode not in (0,70) and r.stderr and not artifact.exists(),(expr,r.stderr)
print("PASS phase4 integer representation: real preprocessing, linked execution=42, signed arithmetic and six diagnosed invalid expressions")
