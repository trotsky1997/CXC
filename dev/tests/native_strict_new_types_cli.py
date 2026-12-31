#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile actual <new>. Declaration coverage must not authorize a lifetime."""
import argparse
import hashlib
import json
import struct
import subprocess
from pathlib import Path


def check(cond, message):
    if not cond:
        raise AssertionError(message)


def loadable(obj):
    """Compare executable/data sections without comparing optional debug info."""
    raw = obj.read_bytes()
    check(raw[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<HH", raw, 16) == (1, 62), obj)
    off, = struct.unpack_from("<Q", raw, 40)
    stride, count, names = struct.unpack_from("<HHH", raw, 58)
    check(stride == 64 and 0 < names < count and off + stride * count <= len(raw), obj)
    table = [struct.unpack_from("<IIQQQQIIQQ", raw, off + stride*i) for i in range(count)]
    start, size = table[names][4:6]
    strings = raw[start:start+size]
    result = []
    for name, kind, flags, _, start, size, _, _, alignment, _ in table:
        if flags & 2:
            check(start + size <= len(raw), obj)
            key = strings[name:strings.index(0, name)].decode("ascii")
            result.append((key, kind, flags, alignment, raw[start:start+size]))
    check(any(k == ".text" and data for k, _, _, _, data in result), obj)
    return result


def main():
    parser = argparse.ArgumentParser()
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--root", type=Path, help="installed Native SDK")
    modes.add_argument("--compiler", type=Path, help="hosted cross-compiler, use SDK sources")
    parser.add_argument("--source-root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--directory", type=Path, required=True)
    opt = parser.parse_args()
    out = opt.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if opt.root:
        root = opt.root.resolve(strict=True)
        compiler = root / "bin/cxc"
        sysroot = root / "sysroot"
        includes = ["--sysroot=" + str(sysroot), "--sdk-component=freestanding-runtime"]
        lib = sysroot / "usr/lib/cxc"
        memory = lib / "freestanding-memory/include"
        exception = lib / "freestanding-functional/include/cx/native_exception_base.hpp"
    else:
        compiler = opt.compiler.resolve(strict=True)
        sdk = opt.source_root.resolve(strict=True) / "sdk"
        minimal = sdk / "native-minimal"
        memory = minimal / "freestanding-memory/include"
        headers = [minimal / "include", memory, minimal / "freestanding-headers/include",
                   minimal / "freestanding-functional/include", sdk / "runtime/include"]
        includes = ["-nostdinc", "-nostdinc++", *["-I" + str(h) for h in headers]]
        exception = sdk / "runtime/include/cx/native_exception_base.hpp"
    header = memory / "new"
    placement = memory / "cx/native_placement_new.hpp" if opt.root else exception.with_name("native_placement_new.hpp")
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *includes]
    observations = {}
    primary = "#include <new>\n"
    entry = "int main(){return 42;}\n"

    def observe(label, source, *, exceptions=True, failure=False, demand=False, required=(), tags=()):
        src = out / (label + ".cpp")
        src.write_text(source)
        objects = []
        report = out / (label + ".jsonl")
        deps = out / (label + ".deps.json")
        for strict in [False, True]:
            name = label + (".strict" if strict else ".ordinary")
            obj = out / (name + ".o")
            argv = [*common, "-fexceptions" if exceptions else "-fno-exceptions"]
            if strict:
                argv += ["--strict", "--safety-report=" + str(report)]
                if not failure:
                    argv.append("--dependency-facts=" + str(deps))
            argv += ["-c", str(src), "-o", str(obj)]
            proc = subprocess.run(argv, cwd=out, capture_output=True, timeout=90)
            (out / (name + ".stderr")).write_bytes(proc.stderr)
            refused = strict and failure
            observations[name] = {"argv": argv, "status": proc.returncode}
            (out / "observations.json").write_text(json.dumps(observations, indent=2) + "\n")
            check(proc.returncode == int(refused) and obj.exists() != refused, (name, proc.stderr))
            objects.append(obj)
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary, = [r for r in rows if r["kind"] == "summary"]
        check(summary["accepted"] is not failure, (label, summary))
        if failure:
            check(summary["errors"] and any(r.get("unsupported") and r.get("code") == "CXN0001" and
                  (not demand or "storage and lifetime proof" in r["message"]) for r in rows), (label, rows))
            return
        check(not summary["errors"] and not summary["unsafe"] and
              all(summary[k] for k in ("validatedLowIR", "validatedABI", "validatedMachine", "validatedObject"))
              and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "machineFunctions", "abiFunctions"))
              and summary["objectBytes"] == objects[1].stat().st_size, label)
        check(summary.get("inlineTagsVerified", 0) == len(tags) and
              sorted(r["name"] for r in summary.get("inlineTags", [])) == sorted(tags), label)
        check(loadable(objects[0]) == loadable(objects[1]), label)
        dep = json.loads(deps.read_text())
        check(dep["accepted"] and dep["complete"] and dep["target"] == "linux-x64", label)
        files = {Path(r["path"]).resolve(): r["sha256"] for r in dep["inputs"]}
        for file in (src, *required):
            check(files.get(file.resolve()) == hashlib.sha256(file.read_bytes()).hexdigest(), (label, file))
        return summary

    actual = (header, placement, exception)
    nothrow = ("_ZSt7nothrow",)
    bare = observe("new-noexceptions", primary + entry, exceptions=False, required=actual)
    full = observe("new-exceptions", primary + entry, required=actual, tags=nothrow)
    check(bare["enumDeclarationChecks"] == full["enumDeclarationChecks"] == 2, "byte and alignment enum")
    observe("placement", "#include <cx/native_placement_new.hpp>\n" + entry, required=(placement, exception))
    observe("type-references", primary + "#include <cx/native_exception_base.hpp>\n" +
            "const std::exception& reason(const std::bad_alloc&);\n" + entry,
            exceptions=False, required=actual)
    aliases = observe("types", primary + """
using Alignment = std::align_val_t;
using Fallback = std::nothrow_t;
void* reserve(std::size_t, Alignment, const Fallback&);
void release(void*, const Fallback&) noexcept;
""" + entry, required=actual, tags=nothrow)
    check(aliases["sdkInertTypeAliasChecks"] == full["sdkInertTypeAliasChecks"] + 2, "alias identity")
    observe("two-tags", primary + "#include <utility>\n" + entry, required=actual, tags=(*nothrow, "_ZSt8in_place"))
    observe("other-names", """
namespace types {enum class Boundary : unsigned long {};}
void* operator new(unsigned long, types::Boundary) = delete;
inline void* operator new(unsigned long, void* area) noexcept {return area;}
inline void operator delete(void*, void*) noexcept {}
""" + entry)

    for name, code in [
        ("direct-operator", "int n=0; ::operator new(4,&n);"),
        ("array-operator", "int n=0; ::operator new[](4,&n);"),
        ("placement-delete", "int n=0; ::operator delete(&n,&n);"),
        ("demand-address", "auto p=static_cast<void* (*)(std::size_t, void*) noexcept>(&::operator new);"),
        ("placement-expression", "int n=0; int* p=::new (&n) int(42);"),
        ("nothrow-new", "int* p=new (std::nothrow) int(42);"),
        ("ordinary-new", "int* p=new int(42);"),
        ("provider-address", "auto p=static_cast<void* (*)(std::size_t)>(&::operator new);"),
    ]:
        observe(name, primary + "int main(){" + code + "return 42;}\n", failure=True, demand=True)
    for enabled in [False, True]:
        observe("deferred-" + str(int(enabled)), primary + "void f(void* p=::operator new(4));\n" + entry,
                exceptions=enabled, failure=True, demand=True)
    observe("deferred-placement", primary + "void f(void* p=::operator new(4, nullptr));\n" + entry,
            failure=True, demand=True)
    observe("instantiate", primary + """
template<class T> void* construct(void* p){return ::new (p) T();}
template void* construct<int>(void*);
""" + entry, failure=True, demand=True)
    for name, code in [("local-tag", "std::nothrow_t tag{};"),
                       ("local-alignment", "std::align_val_t align{};"),
                       ("exception-object", "std::bad_alloc exc;")]:
        observe(name, primary + "int main(){" + code + "return 42;}\n", failure=True)

    # The originals are never edited. These variants are valid ordinary C++
    # and must fail the declaration check even when main calls no operator.
    for name, source, old, new in [
        ("wrong-pointer", placement, "return storage;", "return nullptr;"),
        ("wrong-overload", header, "::operator new(bytes);", "::operator new[](bytes);"),
        ("wrong-size", header, "::operator new[](bytes);", "::operator new[](bytes+1);"),
        ("wrong-release", header, "::operator delete(p);", "::operator delete[](p);"),
        ("wrong-catch", header, "return nullptr;", "return ::operator new(bytes);"),
        ("enum-value", header, "align_val_t : size_t {}", "align_val_t : size_t {value=1}"),
    ]:
        text = source.read_text()
        check(old in text, (name, old))
        path = out / (name + ".hpp")
        path.write_text(text.replace(old, new, 1))
        observe(name, '#include "' + path.name + '"\n' + entry, failure=True)
    print("C++ declaration-only <new>", len(observations) // 2, "ordinary/Strict pairs PASS")


if __name__ == "__main__":
    main()
