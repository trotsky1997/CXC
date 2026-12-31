#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe the selected ordinary runtime's active exception count at cleanup and handler boundaries."""

import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require

QUERY = """#include <exception>
static_assert(noexcept(std::uncaught_exceptions()));
int main() { return std::uncaught_exceptions() == 0 ? 42 : 1; }
"""

UNWIND = """#include <exception>
int samples[16];
int n;
void sample() { samples[n++] = std::uncaught_exceptions(); }
struct Mark {
    ~Mark() { sample(); }
};
struct Outer {
    ~Outer() {
        sample();
        try {
            Mark inner;
            throw 7;
        } catch (int value) {
            if (value != 7) return;
            sample();
        }
        sample();
    }
};
int main() {
    { Mark ordinary; }
    std::exception_ptr saved;
    try {
        try {
            Outer outer;
            throw 42;
        } catch (int value) {
            if (value != 42) return 1;
            sample();
            saved = std::current_exception();
            Mark rethrown;
            throw;
        }
    } catch (int value) {
        if (value != 42) return 2;
        sample();
    }
    if (!saved) return 3;
    try {
        Mark dependent;
        std::rethrow_exception(saved);
    } catch (int value) {
        if (value != 42) return 4;
        sample();
    }
    sample();
    int expected[] = {0,1,2,1,1,0,1,0,1,0,0};
    if (n != 11) return 5;
    for (int i = 0; i < n; ++i) if (samples[i] != expected[i]) return 10+i;
    return 42;
}
"""

ISOLATED = """#include <exception>
#include <thread>
struct Launch {
    int* observed;
    ~Launch() {
        int inside = -1;
        std::thread worker([&]{ inside = std::uncaught_exceptions(); });
        worker.join();
        *observed = inside == 0 ? std::uncaught_exceptions() : -2;
    }
};
int main() {
    int depth = -3;
    try {
        Launch other{&depth};
        throw 1;
    } catch (...) {
        if (std::uncaught_exceptions()) return 1;
    }
    return depth == 1 ? 42 : 2;
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base = [x for x in check.base if not x.startswith("-I")] + ["-nostdinc", "-nostdinc++"]
    wrapper = check.sysroot / "usr/lib/cxc/freestanding-functional/include/exception"
    for name, text in (("query", QUERY), ("unwind", UNWIND), ("isolated", ISOLATED)):
        source = check.work / (name + ".cpp")
        source.write_text(text)
        obj = check.compile_source(source, required=(wrapper,))
        require(b"__cppgm_uncaught_exceptions\x00" in obj.read_bytes(), "missing Native EH call")
        check.link_and_run(name, [obj])
        proof = json.loads((check.work / (name + ".proof.json")).read_bytes())["proof"]
        require(proof["runtimeThreadStateTls"] is True and proof["runtimeEhMembers"] > 0, "missing EH/TLS")
    terminate = check.work / "terminate.cpp"
    terminate.write_text(
        "#include <exception>\nstatic_assert(noexcept(std::terminate()));\nint main(){std::terminate();}\n"
    )
    check.link_and_run("terminate", [check.compile_source(terminate, required=(wrapper,))], 134)
    for name, expr in (
        ("arity", "std::uncaught_exceptions(1)"),
        ("arity_terminate", "std::terminate(1)"),
        ("absent", "std::bad_exception e"),
    ):
        invalid = check.work / (name + ".cpp")
        invalid.write_text("#include <exception>\nint main(){" + expr + ";}\n")
        diag = check.work / (name + ".diag.json")
        obj = check.work / (name + ".o")
        check.run(name, [*check.base, f"--diagnostic-facts={diag}", "-c", invalid, "-o", obj], expected=1)
        report = json.loads(diag.read_bytes())
        require(
            report["accepted"] is False
            and report["complete"] is True
            and not obj.exists()
            and report["source"] == str(invalid)
            and report["diagnostics"][0]["stage"] == "semantic",
            report,
        )
    print("S40HEADER_UNWIND_PASS")


if __name__ == "__main__":
    main()
