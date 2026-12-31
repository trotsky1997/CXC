#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check exact fixed storage selection without authorizing a container or arbitrary use."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require


BASE = """#include <cstddef>
namespace outer::details::base {
template<class U, std::size_t Count> struct pick { using storage = U[Count]; };
template<class U> struct pick<U,0> { using storage = unsigned char; };
}
"""
PATH = "outer::details::base::pick"
MAIN = "int main(){return 42;}\n"
EXPOSE = "template<class U,std::size_t N>using Items=typename " + PATH + "<U,N>::storage;\n"
ROWS = f"using Rows={PATH}<int,2>::storage;\n"
EMPTY = f"using Empty={PATH}<int,0>::storage;\n"
READ = "int main(){Rows a{42,1};return a[0];}\n"


def positives():
    yield "base", BASE + MAIN, False
    yield "dependent", BASE + EXPOSE + MAIN, False
    yield "empty", BASE + EMPTY + MAIN, False
    yield "read", BASE + ROWS + READ, True
    yield "both", BASE + EXPOSE + ROWS + EMPTY + READ, True
    yield "full", BASE + f"using All={PATH}<unsigned char,64>::storage;\n" + MAIN, False
    yield "renamed", BASE.replace("#include <cstddef>", "namespace index {using Size=unsigned long;}").replace(
        "std::size_t", "index::Size") + ROWS + READ, True
    yield "with-utility", "#include <utility>\n" + BASE + ROWS + READ, True


def negatives():
    for name, old, replacement in (
        ("extent", "U[Count]", "U[Count+1]"),
        ("pointer", "U[Count]", "U*[Count]"),
        ("default", "Count>", "Count=1>"),
        ("wrong-zero", "unsigned char", "char"),
        ("wrong-name", "storage = unsigned char", "other = unsigned char"),
        ("wrong-size", "pick<U,0>", "pick<U,1>"),
        ("extra", "U[Count];", "U[Count]; int state;"),
        ("member", "U[Count];", "U[Count]; static int get(){return 1;}"),
        ("no-partial", BASE.splitlines()[3], ""),
        ("signed", "std::size_t Count", "long Count"),
    ):
        require(BASE.count(old) == 1, name)
        yield name, BASE.replace(old, replacement) + MAIN
    yield "altered", BASE + EXPOSE.replace("<U,N>", "<U,N+1>") + MAIN
    yield "opaque", BASE + f"int take({PATH}<int,2>*);\n" + MAIN
    yield "already", BASE + ROWS + f"int take({PATH}<int,2>*);\n" + MAIN
    yield "explicit", BASE + f"template struct {PATH}<int,2>;\n" + MAIN
    yield "indirect", BASE + EXPOSE + "using Alias=Items<int,2>;\n" + MAIN
    yield "alias-repeat", BASE + ROWS + ROWS.replace("Rows", "More") + MAIN
    yield "computed", BASE + ROWS.replace("2>", "1+1>") + MAIN
    yield "too-long", BASE + ROWS.replace("2>", "65>") + MAIN
    yield "read-past", BASE + ROWS + READ.replace("a[0]", "a[2]")
    yield "unchecked-sum", BASE + ROWS + READ.replace("a[0]", "a[0]+a[1]")
    # An independent use beyond this template proof makes these genuine
    # rejection controls, even as other parts of the public headers advance.
    for header in ("array", "algorithm"):
        yield "sdk-" + header, f"#include <{header}>\n" + BASE + f"int take({PATH}<int,2>*);\n" + MAIN


def verify(c, name, text, accept, read=False):
    src = c.work / f"{name}.cpp"
    src.write_text(text)
    ordinary = c.compile_source(src, name + "-ordinary", course_object=True)
    obj, report, deps = [src.with_suffix(suffix) for suffix in (".obj", ".safety.jsonl", ".deps.json")]
    c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                 "-c", src, "-o", obj], expected=int(not accept))
    rows = [json.loads(r) for r in report.read_text().splitlines()]
    summary = rows[-1]
    require(summary["kind"] == "summary" and summary["accepted"] is accept, name)
    if not accept:
        proof = {"read-past": "CX3001", "unchecked-sum": "CX3008"}
        expected = proof.get(name, "CXN0001")
        require(any(r.get("code") == expected for r in rows) and not obj.exists() and not deps.exists(), name)
        if name.startswith("sdk-"):
            actual = json.loads((c.work / f"{name}-ordinary.deps.json").read_text())
            header = ROOT / "sdk/runtime/include/cx/array.hpp"
            row, = [r for r in actual["inputs"] if Path(r["path"]).name == header.name]
            path = Path(row["path"]).resolve(strict=True)
            require(path.is_relative_to(c.sysroot) and hashlib.sha256(path.read_bytes()).hexdigest() ==
                    row["sha256"] == hashlib.sha256(header.read_bytes()).hexdigest(), name)
            lines = {i for i, line in enumerate(header.read_text().splitlines(), start=1) if " struct storage" in line}
            require(len(lines) == 2 and not any(Path(r.get("file", "")).name == "array.hpp" and
                    r.get("line") in lines for r in rows), name)
        return
    require(summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + s] for s in ("LowIR", "ABI", "Machine", "Object")) and
            summary["functions"] == summary["machineFunctions"] == 1, name)
    if read:
        require(all(summary["array" + k + "Checks"] == 1 for k in
                    ("Alias", "Layout", "Lifetime", "Bounds", "Read")) and summary["arrayPhysicalRegions"] == 2, name)
    c.link_and_run(name + "-ordinary-run", [ordinary])
    c.link_and_run(name + "-strict-run", [obj])


def run(c):
    for name, text, read in positives():
        verify(c, name, text, True, read)
    for name, text in negatives():
        verify(c, name, text, False)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    run(c)
    print("Strict fixed storage projections, 8 pairs and 22 refusals passed")


if __name__ == "__main__":
    main()
