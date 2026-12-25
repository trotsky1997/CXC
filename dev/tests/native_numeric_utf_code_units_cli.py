"""PA2/PA3: prove code-unit escapes, scalar UCN rejection, and actual target execution."""
import argparse
import subprocess
import tempfile
from pathlib import Path
p = argparse.ArgumentParser()
p.add_argument("--compiler", type=Path, required=True)
p.add_argument("--elf-host-linker", type=Path, required=True)
a = p.parse_args()
profile = [a.compiler.resolve(), "--backend=native", "--compile-device=cpu", "--target=linux", "-std=c++23"]
src = Path(__file__).resolve().parent / "fixtures/numeric-utf-code-units/unit.cpp"
with tempfile.TemporaryDirectory() as temp:
    d = Path(temp)
    obj = d / "unit.o"
    def run(argv):
        return subprocess.run(argv, cwd=d, text=True, capture_output=True, timeout=60)
    for args in (["-E", "-P", src], ["-c", src, "-o", obj]):
        r = run(profile + args)
        assert r.returncode == 0, (args, r.stderr)
    assert obj.read_bytes()[:4] == b"\x7fELF"
    (d/"main.cpp").write_text('extern "C" unsigned code_unit(unsigned); int main(){return code_unit(0)!=0xd800 || code_unit(1)!=0xffffffffU;}')
    for argv in ([a.elf_host_linker.resolve(), "main.cpp", obj, "-o", "run"], [d/"run"]):
        r=run(argv); assert r.returncode==0,(argv,r.stderr)
    for i, token in enumerate((r"u'\x10000'",r"u8'\o{400}'",r"U'\x100000000'",r"u'\uD800'",r"U'\u{110000}'")):
        bad=d/f"bad{i}.cpp";bad.write_text(f"constexpr auto x = {token};\n")
        out=d/f"bad{i}.o"; r=run(profile+["-c",bad,"-o",out])
        assert r.returncode not in (0,70) and r.stderr and not out.exists(), (token,r.stderr)
print("PASS numeric UTF code units: #if, constant values, real ELF/linked run, 5 independent negatives")
