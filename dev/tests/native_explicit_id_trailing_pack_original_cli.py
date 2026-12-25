# SPDX-License-Identifier: Apache-2.0
"""Original PA31 explicit template argument plus deduced trailing pack."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--fixture-dir", type=Path, required=True)
    parser.add_argument("--nm", type=Path, required=True)
    parser.add_argument("--elf-host-linker", type=Path, required=True)
    args = parser.parse_args()
    with TemporaryDirectory(prefix="cxc-explicit-id-pack-") as work:
        d = Path(work)
        native = [str(args.compiler.resolve()), "--backend=native", "--compile-device=cpu",
                  "--target=linux", "-std=c++11"]
        def run(argv, reject=False):
            argv = [str(x) for x in argv]
            p = subprocess.run(argv, cwd=d, text=True, capture_output=True, timeout=60)
            print(json.dumps(dict(argv=argv, exit=p.returncode,
                                  stdout=p.stdout, stderr=p.stderr)), flush=True)
            if reject:
                assert p.returncode != 0 and "error" in p.stderr.lower(), p
            else:
                assert p.returncode == 0, p.stderr
            return p
        pos = args.fixture_dir/"600-explicit-id-deduces-trailing-pack.t"
        neg = args.fixture_dir/"400-explicit-id-pack-index-out-of-range.t"
        (d/"original.cpp").write_bytes(pos.read_bytes())
        (d/"out-of-range.cpp").write_bytes(neg.read_bytes())
        run([*native, "-c", "original.cpp", "-o", "original.o"])
        assert (d/"original.o").read_bytes()[:5] == b"\x7fELF\x02"
        syms = run([args.nm.resolve(), "-C", "original.o"]).stdout
        assert "select<0u, int>" in syms and "tuple_like<int>&" in syms, syms
        (d/"main.cpp").write_text("int use(); int main(){ return use() == 1 ? 0 : 1; }\n")
        run([args.elf_host_linker.resolve(), "-std=c++11", "main.cpp", "original.o", "-o", "main"])
        run([d/"main"])
        p = run([*native, "-fsyntax-only", "out-of-range.cpp"], reject=True)
        assert "out-of-range.cpp:4:3: static assertion failed: index must be in range" in p.stderr, p.stderr
        assert not (d/"out-of-range.o").exists()
        print("NATIVE_EXPLICIT_ID_TRAILING_PACK_ORIGINAL_PASS")


if __name__ == "__main__":
    main()
