#!/usr/bin/env python3
"""Exercise native x86-64 archive ordering and weak references through CXC."""

import argparse
import os
from pathlib import Path
import platform
import subprocess
import tempfile


START = """\
.text
.globl _start
.type _start,@function
.weak optional_function
_start:
    lea optional_function(%rip), %rax
    test %rax, %rax
    jnz .Lunexpected
    call outer_function
    mov %eax, %edi
    jmp .Lexit
.Lunexpected:
    mov $99, %edi
.Lexit:
    mov $60, %eax
    syscall
.size _start, .-_start
.section .note.GNU-stack,"",@progbits
"""

OUTER = """\
.text
.globl outer_function
.type outer_function,@function
outer_function:
    call inner_function
    ret
.size outer_function, .-outer_function
.section .note.GNU-stack,"",@progbits
"""

INNER = """\
.text
.globl inner_function
.type inner_function,@function
inner_function:
    mov $37, %eax
    ret
.size inner_function, .-inner_function
.section .note.GNU-stack,"",@progbits
"""

OPTIONAL = """\
.text
.globl optional_function
.type optional_function,@function
optional_function:
    ret
.size optional_function, .-optional_function
.section .note.GNU-stack,"",@progbits
"""


def run(command, directory):
    return subprocess.run(
        [str(arg) for arg in command], cwd=directory, stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=120,
        env={**os.environ, "LC_ALL": "C"},
    )


def require_exit(command, directory, expected=0):
    result = run(command, directory)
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
    parser.add_argument("--native-only", action="store_true", help="assemble original source with the actual CXC integrated assembler")
    parser.add_argument("--ar", required=True, type=Path)
    parser.add_argument("--scratch", required=True, type=Path)
    args = parser.parse_args()
    if platform.system() != "Linux" or platform.machine().lower() not in ("x86_64", "amd64"):
        parser.error("this integration test requires Linux x86-64")

    cxc, cc, ar = (path.resolve() for path in (args.cxc, args.cc, args.ar))
    scratch = args.scratch.resolve()
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="cxc-archive-order-", dir=scratch) as temporary:
        directory = Path(temporary)
        for name, source in (("start", START), ("outer", OUTER),
                             ("inner", INNER), ("optional", OPTIONAL)):
            (directory / f"{name}.s").write_text(source, encoding="ascii")
            assembler = [cxc,"--backend=native","--compile-device=cpu","-x","assembler-with-cpp"] if args.native_only else [cc]
            require_exit([*assembler, "-m64", "-c", f"{name}.s", "-o", f"{name}.o"], directory)

        require_exit([ar, "rcs", "libouter.a", "outer.o"], directory)
        require_exit([ar, "rcs", "libinner.a", "inner.o", "optional.o"], directory)
        link = [cxc, "--internal-link", "-nostdlib", "--compile-device=cpu", "start.o"]
        if args.native_only: link.insert(1,"--backend=native")
        require_exit([*link, "libouter.a", "libinner.a", "-o", "ordered"], directory)
        # The weak reference must remain unresolved, so the optional member stays unselected.
        require_exit([directory / "ordered"], directory, expected=37)

        reversed_link = run([*link, "libinner.a", "libouter.a", "-o", "reversed"], directory)
        if reversed_link.returncode == 0:
            raise AssertionError("reversed archives unexpectedly linked successfully")
        diagnostic = reversed_link.stdout + "\n" + reversed_link.stderr
        if "inner_function" not in diagnostic or not any(
            term in diagnostic.lower() for term in ("undefined", "unresolved")
        ):
            raise AssertionError(f"expected undefined inner_function diagnostic:\n{diagnostic}")


if __name__ == "__main__":
    main()
