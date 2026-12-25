# SPDX-License-Identifier: Apache-2.0
"""Original PA31 using-declaration entity identity and true ELF anchor."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--fixture-dir", required=True, type=Path)
    parser.add_argument("--nm", required=True, type=Path)
    parser.add_argument("--elf-host-linker", required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(prefix="cxc-using-identity-") as tmp:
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
            else:
                assert p.returncode == 0, p.stderr
            return p
        positive = args.fixture_dir / "600-hosted-using-function-same-entity-roundtrip.t"
        negative = args.fixture_dir / "400-hosted-using-function-distinct-entity-bad.t"
        (d/"original.cpp").write_bytes(positive.read_bytes())
        (d/"collision.cpp").write_bytes(negative.read_bytes())
        run([*native, "-c", "original.cpp", "-o", "original.o"])
        assert (d/"original.o").read_bytes()[:5] == b"\x7fELF\x02"
        syms = run([args.nm.resolve(), "original.o"]).stdout
        names = [line.strip().split()[-2:] for line in syms.splitlines()]
        assert names.count(["U", "hosted_identity"]) == 1, names
        assert len([name for name in names if name[-1] == "hosted_identity_anchor"]) == 1, names
        assert not any("hosted_bridge" in name[-1] for name in names), names
        # A separate normal host provider witnesses the native pointer anchor.
        (d/"provider.cpp").write_text(
            'extern "C" int hosted_identity(int x) { return x + 1; }\n'
            'extern int (*hosted_identity_anchor)(int);\n'
            'int main() { return hosted_identity_anchor == &hosted_identity && '
            'hosted_identity_anchor(41) == 42 ? 0 : 1; }\n')
        run([args.elf_host_linker.resolve(), "-std=c++11", "provider.cpp",
             "original.o", "-o", "identity"])
        run([d/"identity"])
        run([*native, "-fsyntax-only", "collision.cpp"], reject=True)
        assert not (d/"collision.o").exists()
        print("NATIVE_USING_DECLARATION_ENTITY_IDENTITY_ORIGINAL_PASS")


if __name__ == "__main__":
    main()
