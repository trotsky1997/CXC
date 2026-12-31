#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile the actual unused inline object slot. No lifetime is granted."""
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
    header = runtime / "cx/inline_object_slot.hpp"
    placement = memory / "cx/native_placement_new.hpp" if opt.root else runtime / "cx/native_placement_new.hpp"
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *flags]
    observations = {}
    include = "#include <cx/inline_object_slot.hpp>\n"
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

    paired = (header, memory / "new", placement)
    tag = ("_ZSt7nothrow",)
    observe("slot", include + entry, positive=True, requires=(header,))
    observe("new-before", "#include <new>\n" + include + entry, positive=True, requires=paired, tags=tag)
    observe("new-after", include + "#include <new>\n" + entry, positive=True, requires=paired, tags=tag)
    observe("without-exceptions", include + "#include <new>\n" + entry, positive=True, requires=paired, exceptions=False)
    observe("names-only", include +
            "void f(cx::rt::inline_slot_detail::storage*,cx::rt::inline_slot_detail::placement_address*);\n" +
            entry, positive=True, requires=(header,))
    # A differently named family, preserving the same actual C++ bindings.
    original = header.read_text()
    renamed = out / "renamed.hpp"
    renamed.write_text(original.replace("placement_address", "untyped").replace("bytes_", "raw_")
                       .replace("inline_slot_detail", "rebind").replace("inline_object_slot", "Box"))
    observe("renamed", '#include "renamed.hpp"\n' + entry, positive=True, requires=(renamed,))

    detail = "cx::rt::inline_slot_detail::"
    typ = "cx::rt::inline_object_slot<int>"
    place = detail + "placement_address"
    storage = detail + "storage"
    guard = detail + "type_constraints"
    for name, line in [
        ("place", f"int n=0; ::operator new(4,{place}{{&n}});"),
        ("place-expression", f"int n=0; ::new({place}{{&n}}) int(42);"),
        ("release", f"int n=0; ::operator delete(&n,{place}{{&n}});"),
        ("take-address", f"auto p=static_cast<void* (*)(std::size_t,{place}) noexcept>(&::operator new);"),
    ]:
        observe(name, include + "int main(){" + line + "return 42;}\n", reason="storage and lifetime")
    observe("place-default", include + f"void f(void* p=::operator new(4,{place}{{nullptr}}));\n" + entry,
            reason="storage and lifetime")
    for name, line in [
        ("guard-use", f"void f({guard}<int>*);"),
        ("guard-repeat", f"template<class T> void f({guard}<T>*);"),
        ("guard-explicit", f"template struct {guard}<int>;"),
        ("owner-type", f"void f({typ}*);"),
        ("owner-explicit", f"template class {typ};"),
        ("store-unevaluated", f"void f(decltype(&{storage}::destroy<int>));"),
        ("store-default", f"void f(void (*p)(int*)=&{storage}::destroy<int>);"),
        ("store-explicit", f"template int* {storage}::construct<int>() noexcept;"),
    ]:
        observe(name, include + line + "\n" + entry)
    for name, line in [
        ("token-object", f"{place} a{{}};"),
        ("store-object", f"{storage} s;"),
        ("store-construction", f"{storage} s; s.construct<int>();"),
        ("store-address", f"auto p=&{storage}::destroy<int>;"),
        ("owner-object", f"{typ} s;"),
        ("owner-construction", f"{typ} s; s.emplace(42);"),
        ("owner-reset", f"{typ} s; s.reset();"),
        ("owner-transfer", f"{typ} s; {typ} t; s.transfer_from(t);"),
    ]:
        observe(name, include + "int main(){" + line + "return 42;}\n")
    # Make independent private copies. Each mutation must still pass
    # ordinary C++, so parsing errors cannot satisfy the negative tests.
    for name, old, new in [
        ("wrong-pointer", "return place.address;", "return nullptr;"),
        ("wrong-width", "bytes_[64]", "bytes_[32]"),
        ("wrong-alignment", "alignas(16)", "alignas(8)"),
        ("wrong-bound", "sizeof(T) <= 64", "sizeof(T) <= 128"),
        ("stale-guard", "validated = true", "validated = false"),
        ("wrong-storage", "static_cast<void*>(bytes_)", "static_cast<void*>(nullptr)"),
        ("missing-destruction", "object->~T();", "(void)object;"),
        ("missing-reset", "active_ = nullptr;", "active_ = object;"),
        ("missing-source-check", "|| !source.active_", ""),
        ("wrong-transfer", "source.reset();", "reset();"),
    ]:
        check(old in original, (name, old))
        variant = out / (name + ".hpp")
        variant.write_text(original.replace(old, new, 1))
        observe(name, '#include "' + variant.name + '"\n' + entry)
    print("C++ unused inline object slot", len(observations) // 2, "ordinary/Strict pairs PASS")


if __name__ == "__main__":
    main()
