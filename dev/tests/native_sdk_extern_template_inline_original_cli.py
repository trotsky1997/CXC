# SPDX-License-Identifier: Apache-2.0
"""Exact PA32 explicit-instantiation declaration ABI and link/run contract."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--elf-host-linker", required=True, type=Path)
    p.add_argument("--nm", required=True, type=Path)
    p.add_argument("--fixture", required=True, type=Path)
    p.add_argument("--include", action="append", type=Path, required=True)
    p.add_argument("--sdk-lib", type=Path, required=True)
    args = p.parse_args()
    source_base = args.fixture.resolve()
    with TemporaryDirectory(prefix="cxc-extern-template-inline-") as tmp:
        d = Path(tmp)
        def run(cmd, expected=0):
            p = subprocess.run([str(x) for x in cmd], cwd=d, capture_output=True,
                               text=True, timeout=120)
            print(json.dumps(dict(argv=[str(x) for x in cmd], exit=p.returncode,
                                  stdout=p.stdout, stderr=p.stderr)), flush=True)
            if expected is None:
                assert p.returncode != 0 and "error" in p.stderr.lower(), p
            else:
                assert p.returncode == expected, p.stderr
            return p
        native = [args.compiler.resolve(), "--backend=native", "--compile-device=cpu",
                  "--target=linux", "-std=c++11", "-D_POSIX_C_SOURCE=200809L",
                  *("-I" + str(x.resolve()) for x in args.include)]
        originals = [source_base, source_base.with_suffix(".2"),
                     source_base.with_suffix("").with_suffix(".lib.instantiation.cpp")]
        for i, src in enumerate(originals):
            dst = d / f"original-{i}.cpp"
            dst.write_bytes(src.read_bytes())
            # The original .lib.instantiation.cpp is the external host-library
            # producer; do not replace either native consumer with host GCC.
            cmd = native if i < 2 else [args.elf_host_linker.resolve(), "-std=c++11"]
            run([*cmd, "-c", dst, "-o", d / f"original-{i}.o"])
        for i in (0, 1):
            obj = d / f"original-{i}.o"
            assert obj.read_bytes()[:5] == b"\x7fELF\x02"
            raw = run([args.nm.resolve(), obj]).stdout
            lines = [line.strip().split()[-2:] for line in raw.splitlines() if line.strip()]
            assert ["U", "_ZNK3BoxIcE4sizeEv"] in lines, lines
            assert ["W", "_ZNK3BoxIcE7compareEi"] in lines, lines
            assert ["W", "_ZN3BoxIcED2Ev"] in lines, lines
        exe = d / "main"
        run([args.elf_host_linker.resolve(), d/"original-0.o", d/"original-1.o",
             d/"original-2.o", "-L" + str(args.sdk_lib.resolve()),
             "-Wl,-rpath," + str(args.sdk_lib.resolve()), "-lstdc++", "-o", exe])
        p = run([exe])
        expected = source_base.with_suffix("").with_suffix(".ref.program.stdout").read_text()
        assert p.stdout == expected, p.stdout
        (d / "wrong.cpp").write_text(
            "template<class T> struct Box { int size() const; };\n"
            "template<class T> int Box<T>::size() const { return 1; }\n"
            "extern template int Box<char>::size(int) const;\n")
        run([*native, "-fsyntax-only", d/"wrong.cpp"], expected=None)
        print("NATIVE_SDK_EXTERN_TEMPLATE_INLINE_ORIGINAL_PASS")


if __name__ == "__main__":
    main()
