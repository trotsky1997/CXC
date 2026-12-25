# SPDX-License-Identifier: Apache-2.0
"""Original PA31 recursive substitution failure and bounded runtime witness."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--fixture", required=True, type=Path)
    parser.add_argument("--nm", required=True, type=Path)
    parser.add_argument("--elf-host-linker", required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(prefix="cxc-recursive-sfinae-") as tmp:
        d = Path(tmp)
        native = [str(args.compiler.resolve()), "--backend=native", "--compile-device=cpu",
                  "--target=linux", "-std=c++11"]
        def run(argv, reject=False):
            argv = [str(x) for x in argv]
            p = subprocess.run(argv, cwd=d, text=True, capture_output=True, timeout=60)
            print(json.dumps(dict(argv=argv, exit=p.returncode,
                                  stdout=p.stdout, stderr=p.stderr)), flush=True)
            if reject:
                assert p.returncode != 0 and "error" in p.stderr.lower(), p
                assert "internal compiler error" not in p.stderr.lower(), p.stderr
            else:
                assert p.returncode == 0, p.stderr
            return p
        (d/"original.cpp").write_bytes(args.fixture.read_bytes())
        run([*native, "-fsyntax-only", "original.cpp"])
        (d/"runtime.cpp").write_text(
            '#include "original.cpp"\n'
            'int observed = 0;\n'
            'stream& stream::operator<<(int value) { observed = value; return *this; }\n'
            'template<class> long probe(...) { return 17; }\n'
            'int main() { stream s; stream& r = (s << 42); '
            'return &r == &s && observed == 42 && probe<blocked>(0) == 17 ? 0 : 1; }\n')
        run([*native, "-c", "runtime.cpp", "-o", "runtime.o"])
        assert (d/"runtime.o").read_bytes()[:5] == b"\x7fELF\x02"
        syms = run([args.nm.resolve(), "-C", "runtime.o"]).stdout
        assert "stream::operator<<(int)" in syms and "probe<blocked>(...)" in syms, syms
        run([args.elf_host_linker.resolve(), "runtime.o", "-o", "runtime"])
        run([d/"runtime"])
        (d/"negative.cpp").write_text(
            '#include "original.cpp"\n'
            'using no_inserter = decltype(declval<blocked&>() << declval<int>());\n')
        run([*native, "-fsyntax-only", "negative.cpp"], reject=True)
        assert not (d/"negative.o").exists()
        print("NATIVE_REENTRANT_RESULT_SFINAE_ORIGINAL_PASS")


if __name__ == "__main__":
    main()
