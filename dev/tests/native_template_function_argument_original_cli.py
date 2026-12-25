# SPDX-License-Identifier: Apache-2.0
"""Original PA31 dependent function argument type and boolean-value alias."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--fixture", type=Path, required=True)
    parser.add_argument("--nm", type=Path, required=True)
    parser.add_argument("--elf-host-linker", type=Path, required=True)
    args = parser.parse_args()
    with TemporaryDirectory(prefix="cxc-template-argument-") as tmp:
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
            'int choose(flag<false>&) { return 17; }\n'
            'int choose(flag<true>&) { return 29; }\n'
            'long typed_argument(predicate<long>::argument_type n) { return n; }\n'
            'int main() { return choose(zero)==17 && choose(one)==29 && '
            'typed_argument(42L)==42L ? 0 : 1; }\n')
        run([*native, "-c", "runtime.cpp", "-o", "runtime.o"])
        assert (d/"runtime.o").read_bytes()[:5] == b"\x7fELF\x02"
        actual = run([args.nm.resolve(), "-C", "runtime.o"]).stdout
        assert "choose(flag<false>&)" in actual, actual
        assert "choose(flag<true>&)" in actual, actual
        assert "typed_argument(long)" in actual, actual
        run([args.elf_host_linker.resolve(), "runtime.o", "-o", "runtime"])
        run([d/"runtime"])
        (d/"wrong.cpp").write_text(
            '#include "original.cpp"\n'
            'flag<true>& wrong = zero;\n')
        run([*native, "-fsyntax-only", "wrong.cpp"], reject=True)
        assert not (d/"wrong.o").exists()
        print("NATIVE_TEMPLATE_FUNCTION_ARGUMENT_ORIGINAL_PASS")


if __name__ == "__main__":
    main()
