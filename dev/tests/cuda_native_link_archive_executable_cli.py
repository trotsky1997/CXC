#!/usr/bin/env python3
"""Exercise native executable linking and archive extraction through CXC on Linux x86-64."""

import argparse
import json
import os
from pathlib import Path
import platform
import subprocess
import tempfile


START = """\
.text
.globl _start
.type _start,@function
_start:
    call archive_function
    mov saved_address(%rip), %rcx
    add (%rcx), %eax
    mov %eax, %edi
    mov $60, %eax
    syscall
.size _start, .-_start
.data
.globl saved_address
.type saved_address,@object
saved_address:
    .quad archive_value
.size saved_address, .-saved_address
.section .note.GNU-stack,"",@progbits
"""

PROVIDER = """\
.text
.globl archive_function
.type archive_function,@function
archive_function:
    mov archive_value(%rip), %eax
    ret
.size archive_function, .-archive_function
.data
.globl archive_value
.type archive_value,@object
archive_value:
    .long 37
.size archive_value, .-archive_value
.section .note.GNU-stack,"",@progbits
"""

UNSELECTED = """\
.text
.globl unused_archive_function
.type unused_archive_function,@function
unused_archive_function:
    call missing_archive_dependency
    ret
.size unused_archive_function, .-unused_archive_function
.section .note.GNU-stack,"",@progbits
"""


def run(command, directory, expected=0):
    result = subprocess.run(
        [str(arg) for arg in command], cwd=directory, stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=120,
        env={**os.environ, "LC_ALL": "C"},
    )
    if result.returncode != expected:
        raise AssertionError(
            f"{command!r}: expected exit {expected}, got {result.returncode}\n"
            f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}"
        )
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", required=True, type=Path)
    parser.add_argument("--cc", required=True, type=Path)
    parser.add_argument("--ar", required=True, type=Path)
    parser.add_argument("--scratch", required=True, type=Path)
    args = parser.parse_args()
    if platform.system() != "Linux" or platform.machine().lower() not in ("x86_64", "amd64"):
        parser.error("this integration test requires Linux x86-64")
    cxc, cc, ar = (path.resolve() for path in (args.cxc, args.cc, args.ar))
    scratch = args.scratch.resolve()
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="cxc-archive-", dir=scratch) as temporary:
        directory = Path(temporary)
        for name, source in (("start", START), ("provider", PROVIDER), ("unused", UNSELECTED)):
            (directory / f"{name}.s").write_text(source, encoding="ascii")
            run([cc, "-m64", "-c", f"{name}.s", "-o", f"{name}.o"], directory)
        run([ar, "rcs", "libfixture.a", "provider.o", "unused.o"], directory)
        run([
            cxc, "--internal-link", "-nostdlib", "--compile-device=gpu", "--emit-link-facts=link.json",
            "start.o", "libfixture.a", "-o", "fixture-exe",
        ], directory)
        facts = json.loads((directory / "link.json").read_text(encoding="utf-8"))
        assert facts["schema"] == "cxc.native-link-facts.v1" and facts["requested"] == "gpu", facts
        assert facts["symbols"]["gpu"] > 0 and facts["relocations"]["gpu"] > 0, facts
        assert facts["archives"]["selectedMembers"] == 1, facts
        assert facts["archives"]["gpu"] > 0, facts
        run([directory / "fixture-exe"], directory, expected=74)


if __name__ == "__main__":
    main()
