#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe optional declarations and reject unproved lifetime demands."""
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
    header = (memory if opt.root else runtime) / "cx/native_optional.hpp"
    slot = runtime / "cx/inline_object_slot.hpp"
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *flags]
    observations = {}
    include = "#include <optional>\n"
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

    deps = (header, slot)
    tags = ("_ZSt7nullopt", "_ZSt8in_place")
    observe("optional", include + entry, positive=True, requires=(*deps, memory / "optional"), tags=tags)
    observe("direct", "#include <cx/native_optional.hpp>\n" + entry, positive=True, requires=deps, tags=tags)
    observe("without-exceptions", include + entry, positive=True, exceptions=False, requires=deps, tags=tags)
    observe("reincluded", include + include + entry, positive=True, requires=deps, tags=tags)
    original = header.read_text()
    renamed = out / "renamed.hpp"
    # A different namespace and class, field, tag-type, member and
    # parameter spellings. The same dependent relationships must suffice.
    renamed.write_text(original.replace("optional", "maybe").replace("engaged_", "present_")
                       .replace("storage_", "area_")
                       .replace("has_value", "active").replace("fallback", "otherwise")
                       .replace("nullopt_t", "vacant_t").replace("ptr()", "address_of()"))
    observe("renamed", '#include "renamed.hpp"\n' + entry, positive=True, requires=(renamed, slot), tags=tags)
    allocator = memory / "cx/native_allocator.hpp" if opt.root else runtime / "cx/native_allocator.hpp"
    for name, both in (("before", include + "#include <cx/native_allocator.hpp>\n"),
                       ("after", "#include <cx/native_allocator.hpp>\n" + include)):
        observe(name, both + entry, positive=True, requires=(*deps, allocator), tags=tags)

    # A use that does not emit code can still request a specialization.
    # Keep each veto independently observable on otherwise valid input.
    detail = "cx::rt::native_optional_detail::"
    for name, text in [
        ("alias", "using A=std::optional<int>;"),
        ("pointer", "using P=std::optional<unsigned>*;"),
        ("incomplete", "struct Record; using P=std::optional<Record>*;"),
        ("repeated", "template<class T>using P=std::optional<T>;"),
        ("extern", "extern template class std::optional<int>;"),
        ("size", "static_assert(sizeof(std::optional<int>)>=4);"),
        ("storage", f"using A={detail}storage<int>;"),
        ("array", f"using A={detail}array_type<int[]>;"),
        ("owner", f"using A={detail}owner_type<std::optional<int>>;"),
        ("owner-extra", f"template<class T,class U>using A={detail}owner_type<U>;"),
        ("dependent-storage", f"template<class T>using A={detail}storage<T>;"),
    ]:
        observe(name, include + text + "\n" + entry)
    for name, code in [
        ("integral", "std::optional<int> x; return x?1:42;"),
        ("owning", "std::optional<double> x; return x?1:42;"),
        ("move", "std::optional<double> x{1.0}; auto y=static_cast<std::optional<double>&&>(x); return y?42:1;"),
        ("copy", "std::optional<double> x{1.0}; auto y=x; return y?42:1;"),
        ("store", "std::optional<double> x; x.emplace(1.0); return x?42:1;"),
        ("clear", "std::optional<double> x{1.0}; x.reset(); return x?1:42;"),
        ("checked", "std::optional<int> x{42}; return x.value();"),
        ("dereference", "std::optional<int> x{42}; return *x;"),
        ("fallback", "std::optional<int> x; return x.value_or(42);"),
        ("compare", "std::optional<int> x{42}; return x==42?42:1;"),
        ("reverse", "std::optional<int> x{42}; return 42==x?42:1;"),
        ("address", "auto p=&std::optional<int>::has_value; return p?42:1;"),
    ]:
        observe(name, include + "int main(){" + code + "}\n")

    for name, old, new in [
        ("bound", "sizeof(T)<=1024", "sizeof(T)<=1025"),
        ("alignment", "alignof(T)<=16", "alignof(T)<=32"),
        ("unbounded", "!cx::rt::native_optional_detail::array_type<T>::value", "true"),
        ("copy-flag", "__is_constructible(T,const T&)", "__is_constructible(T,T&&)"),
        ("throwing", "__is_nothrow_destructible(T)", "__is_destructible(T)"),
        ("initial", "bool engaged_=false;", "bool engaged_=true;"),
        ("placement", "placement_address{ptr()}", "placement_address{nullptr}"),
        ("wrong-publication", "engaged_=true;", "engaged_=false;"),
        ("late-destroy", "storage_.value.~T();\n        engaged_=false;",
                         "engaged_=false;\n        storage_.value.~T();"),
        ("reset-guard", "if(!engaged_)return;", "if(engaged_)return;"),
        ("check-guard", "if(!engaged_)__builtin_trap();", "if(engaged_)__builtin_trap();"),
        ("no-check", "if (!engaged_) __builtin_trap();", ""),
        ("exception", "throw bad_optional_access();", "throw 42;"),
        ("integral-constraint", "__is_integral(T)", "__is_floating_point(T)"),
        ("mixed-cmp", "*value==other", "other==*value"),
        ("dtor", "~optional() noexcept {reset();}", "~optional() noexcept {}"),
        ("emplace", "reset();\n        construct(cx::rt::forward<Args>(args)...);",
                    "construct(cx::rt::forward<Args>(args)...);"),
        ("copy-source", "construct(other.storage_.value);", "construct(storage_.value);"),
        ("move-source", "construct(cx::rt::move(other.storage_.value));", "construct(other.storage_.value);"),
        ("assignment", "storage_.value=other.storage_.value;", "storage_.value=storage_.value;"),
        ("ctor-flag", "engaged_(true)", "engaged_(false)"),
        ("integral-clear", "engaged_=false;data_=T{};", "engaged_=false;"),
        ("integral-access", "check();return data_;", "return data_;"),
        ("pointer-return", "return __builtin_addressof(storage_.value);", "return nullptr;"),
        ("relation", "left.storage_.value<right.storage_.value", "right.storage_.value<left.storage_.value"),
        ("guard", "if(!engaged_)throw bad_optional_access();", "if(engaged_)throw bad_optional_access();"),
        ("removed-copy-check", "optional(const T& value) requires (copyable)", "optional(const T& value)"),
        ("hidden-emit", "    T data_{};", "    inline static int extra=3; T data_{};"),
    ]:
        check(old in original, name)
        private = out / (name + ".hpp")
        private.write_text(original.replace(old, new, 1))
        observe(name, f'#include "{private.name}"\n' + entry)
    print("optional declaration cases:", len(observations) // 2)


if __name__ == "__main__":
    main()
