#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe allocator declarations and reject unproved lifetime demands."""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path

from native_strict_new_types_cli import check, loadable


def main():
    parser = argparse.ArgumentParser()
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--root", type=Path, help="installed Native SDK")
    modes.add_argument("--compiler", type=Path, help="hosted CXC, use source SDK")
    parser.add_argument("--source-root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--directory", type=Path, required=True)
    opt = parser.parse_args()
    out = opt.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if opt.root:
        root = opt.root.resolve(strict=True)
        compiler = root / "bin/cxc"
        sysroot = root / "sysroot"
        flags = ["--sysroot=" + str(sysroot), "--sdk-component=freestanding-runtime"]
        lib = sysroot / "usr/lib/cxc"
        runtime = lib / "freestanding-functional/include"
        memory = lib / "freestanding-memory/include"
    else:
        compiler = opt.compiler.resolve(strict=True)
        sdk = opt.source_root.resolve(strict=True) / "sdk"
        runtime = sdk / "runtime/include"
        minimal = sdk / "native-minimal"
        memory = minimal / "freestanding-memory/include"
        paths = [minimal / "include", memory, minimal / "freestanding-headers/include",
                 minimal / "freestanding-functional/include", runtime]
        flags = ["-nostdinc", "-nostdinc++", *["-I" + str(h) for h in paths]]
    header = (memory if opt.root else runtime) / "cx/native_allocator.hpp"
    slot = runtime / "cx/inline_object_slot.hpp"
    placement = memory / "cx/native_placement_new.hpp" if opt.root else runtime / "cx/native_placement_new.hpp"
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *flags]
    observations = {}
    include = "#include <cx/native_allocator.hpp>\n"
    entry = "int main(){return 42;}\n"

    def observe(name, text, *, positive=False, exceptions=True, requires=(), tags=(), reason=""):
        source = out / (name + ".cpp")
        source.write_text(text)
        products = []
        report = out / (name + ".jsonl")
        deps = out / (name + ".deps.json")
        for strict in (False, True):
            product = name + (".strict" if strict else ".ordinary")
            obj = out / (product + ".o")
            argv = [*common, "-fexceptions" if exceptions else "-fno-exceptions"]
            if strict:
                argv += ["--strict", "--safety-report=" + str(report)]
                if positive:
                    argv.append("--dependency-facts=" + str(deps))
            argv += ["-c", str(source), "-o", str(obj)]
            proc = subprocess.run(argv, cwd=out, capture_output=True, timeout=90)
            (out / (product + ".stderr")).write_bytes(proc.stderr)
            observations[product] = {"argv": argv, "status": proc.returncode}
            (out / "observations.json").write_text(json.dumps(observations, indent=2) + "\n")
            accepted = positive or not strict
            check(proc.returncode == int(not accepted) and obj.exists() == accepted, (product, proc.stderr))
            products.append(obj)
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary, = [r for r in rows if r["kind"] == "summary"]
        check(summary["accepted"] is positive, name)
        if not positive:
            check(summary["errors"] and any(r.get("unsupported") and r.get("code") == "CXN0001" and
                  reason in r["message"] for r in rows), (name, rows))
            return
        check(not summary["errors"] and not summary["unsafe"] and
              all(summary[k] for k in ("validatedLowIR", "validatedABI", "validatedMachine", "validatedObject"))
              and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "machineFunctions", "abiFunctions"))
              and summary["objectBytes"] == products[1].stat().st_size, name)
        check(summary.get("inlineTagsVerified", 0) == len(tags) and
              sorted(t["name"] for t in summary.get("inlineTags", [])) == sorted(tags), name)
        check(loadable(products[0]) == loadable(products[1]), name)
        data = json.loads(deps.read_text())
        check(data["accepted"] and data["complete"] and data["target"] == "linux-x64", name)
        files = {Path(r["path"]).resolve(): r["sha256"] for r in data["inputs"]}
        for f in (source, *requires):
            check(files.get(f.resolve()) == hashlib.sha256(f.read_bytes()).hexdigest(), (name, f))

    paired = (header, slot, memory / "new", placement)
    tag = ("_ZSt7nothrow",)
    observe("allocator", include + entry, positive=True, requires=(header, slot))
    observe("new-before", "#include <new>\n" + include + entry, positive=True, requires=paired, tags=tag)
    observe("new-after", include + "#include <new>\n" + entry, positive=True, requires=paired, tags=tag)
    observe("no-exceptions", include + entry, positive=True, exceptions=False, requires=(header, slot))
    typ = "std::allocator<char>"
    observe("alias", include + f"using A={typ};\n" + entry, positive=True, requires=(header, slot))
    observe("incomplete", include + "struct Cell; using A=std::allocator<Cell>;\n" + entry,
            positive=True, requires=(header, slot))
    # Renaming the complete family and changing its physical input must
    # preserve checking of the same declarations and dependent expressions.
    original = header.read_text()
    renamed = out / "renamed.hpp"
    renamed.write_text(original.replace("allocator", "stock").replace("maximum_count", "ceiling")
                       .replace("destination", "where").replace("rebind", "retype"))
    observe("renamed", '#include "renamed.hpp"\nusing A=std::stock<char>;\n' + entry,
            positive=True, requires=(renamed, slot))

    # Each negative source also goes through ordinary object generation.
    # No invalid C++ or missing include can stand in for a Strict finding.
    detail = "cx::rt::native_allocator_detail::"
    for name, line in [
        ("allocate", f"{typ} a; char* p=a.allocate(1); a.deallocate(p,1);"),
        ("trait-allocate", f"{typ} a; std::allocator_traits<{typ}>::allocate(a,1);"),
        ("actual-construction", "char x; std::construct_at(&x);"),
        ("actual-destruction", "char x=0; std::destroy_at(&x);"),
        ("delegate", f"char x; {detail}construct<char>(&x);"),
        ("limit-call", f"{detail}maximum_count<char>();"),
        ("comparator", f"{typ} a; (void)(a==a);"),
        ("take-address", "auto p=&std::destroy_at<char>;"),
    ]:
        observe(name, include + "int main(){" + line + "return 42;}\n")
    for name, line in [
        ("explicit", f"template class {typ};"),
        ("trait-instance", f"using A=std::allocator_traits<{typ}>;"),
        ("dependent-repeat", "template<class T> struct X {std::allocator<T> a;};"),
        ("default-demand", "void g(void(*p)(char*)=&std::destroy_at<char>);"),
        ("unevaluated-demand", f"void g(decltype(&{detail}maximum_count<char>));"),
    ]:
        observe(name, include + line + "\n" + entry)

    for name, old, new in [
        ("limit-denominator", "/sizeof(T)", "/sizeof(char)"),
        ("placement-source", "static_cast<void*>(destination)", "static_cast<void*>(nullptr)"),
        ("array-operand", "__builtin_addressof(element)", "value"),
        ("over-limit", "if (count>", "if (count>="),
        ("wrong-extent", "count*sizeof(T)", "count+sizeof(T)"),
        ("wrong-free", "static_cast<void*>(memory)", "static_cast<void*>(nullptr)"),
        ("policy", "using is_always_equal=cx::rt::true_type;", "using is_always_equal=cx::rt::false_type;"),
        ("rebind", "using other=allocator<U>;", "using other=allocator<T>;"),
        ("equality", "return true;", "return false;"),
        ("traits-call", "a.allocate(n)", "a.allocate(n+1)"),
        ("traits-copy", "return a;", "return {};"),
        ("traits-destroy", "{ p->~U(); }", "{}"),
    ]:
        check(old in original, name)
        private = out / (name + ".hpp")
        private.write_text(original.replace(old, new, 1))
        observe(name, f'#include "{private.name}"\n' + entry)
    print("allocator declaration cases:", len(observations) // 2)


if __name__ == "__main__":
    main()
