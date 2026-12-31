#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe closed non-emitted exception handle declarations and reject unproved lifetime demands."""
import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path

from native_strict_new_types_cli import check, loadable

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
from native_self_bootstrap import checked_exception_handles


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
    header = (runtime if opt.root else minimal / "freestanding-functional/include") / "exception"
    base = runtime / "cx/native_exception_base.hpp"
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *flags]
    observations = {}
    include = "#include <exception>\n"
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
        expected = (21, 11, 21) if exceptions else (0, 0, 0)
        check(tuple(summary[k] for k in ("dormantExceptionFunctions", "dormantExceptionEdges",
                                         "dormantExceptionNotLowered")) == expected and not summary["abiCalls"], name)
        check(checked_exception_handles(summary), name)
        if name == "exception":
            fields = [k for k in summary if k.startswith("dormantException")]
            for k in fields:
                check(not checked_exception_handles({p: v for p, v in summary.items() if p != k}), k)
                for value in (True, 0, -1, summary[k] + 1, str(summary[k])):
                    check(not checked_exception_handles({**summary, k: value}), (k, value))
            check(not checked_exception_handles({**summary, "dormantExceptionExtra": 1}), name)
            check(not checked_exception_handles({**summary, "emptyTranslationUnit": True}), name)
        check(loadable(products[0]) == loadable(products[1]), name)
        data = json.loads(deps.read_text())
        check(data["accepted"] and data["complete"] and data["target"] == "linux-x64", name)
        files = {Path(r["path"]).resolve(): r["sha256"] for r in data["inputs"]}
        for f in (source, *requires):
            check(files.get(f.resolve()) == hashlib.sha256(f.read_bytes()).hexdigest(), (name, f))

    required = (header, base)
    observe("exception", include + entry, positive=True, requires=required)
    observe("twice", include + include + entry, positive=True, requires=required)
    observe("without-exceptions", include + entry, positive=True, exceptions=False, requires=required)
    observe("base-before", "#include <cx/native_exception_base.hpp>\n" + include + entry,
            positive=True, requires=required)
    for n, extra, tags in [
        ("new", "#include <new>\n", ("_ZSt7nothrow",)),
        ("utility", "#include <utility>\n", ("_ZSt8in_place",)),
    ]:
        observe(n + "-first", extra + include + entry, positive=True, requires=required, tags=tags)
        observe(n + "-last", include + extra + entry, positive=True, requires=required, tags=tags)

    original = header.read_text()
    alternate = out / "receipt.hpp"
    alternate.write_text(original.replace("namespace std", "namespace user")
                         .replace("__cppgm_", "app_").replace("exception_ptr", "handle")
                         .replace("uncaught_exceptions", "crossing").replace("primary_", "value_")
                         .replace("current_exception", "capture").replace("rethrow_exception", "resume")
                         .replace("other", "source").replace("swap", "exchange"))
    observe("relocated", '#include "receipt.hpp"\n' + entry, positive=True, requires=(alternate, base))

    # Ensure that a second direct call or an address use cannot disappear
    # when the ordinary root demand list already has the same target.
    for name, code in [
        ("count", "return std::uncaught_exceptions();"),
        ("default", "std::exception_ptr a; return 42;"),
        ("null", "std::exception_ptr a(nullptr); return a?1:42;"),
        ("current", "auto p=std::current_exception();return p?1:42;"),
        ("copy", "std::exception_ptr a;auto b=a;return b?1:42;"),
        ("move", "std::exception_ptr a;auto b=static_cast<std::exception_ptr&&>(a);return b?1:42;"),
        ("assign", "std::exception_ptr a,b; a=b;return 42;"),
        ("transfer", "std::exception_ptr a,b; a=static_cast<std::exception_ptr&&>(b);return 42;"),
        ("compare", "std::exception_ptr a,b;return a==b?42:1;"),
        ("exchange", "std::exception_ptr a,b;a.swap(b);return 42;"),
        ("swap", "std::exception_ptr a,b;std::swap(a,b);return 42;"),
        ("factory", "auto p=std::make_exception_ptr(42); return p?42:1;"),
        ("rethrow", "std::rethrow_exception(std::current_exception());return 42;"),
        ("factory-address", "auto f=&std::make_exception_ptr<int>; return f?42:1;"),
        ("getter-address", "auto f=&std::current_exception; return f?42:1;"),
        ("raise-address", "auto f=&std::rethrow_exception; return f?42:1;"),
        ("method-address", "auto f=&std::exception_ptr::swap; return f?42:1;"),
        ("callback-address", "auto f=&__cppgm_exception_retain; return f?42:1;"),
        ("callback-count", "return __cppgm_uncaught_exceptions();"),
        ("callback-current", "return __cppgm_exception_current()?1:42;"),
        ("callback-retain", "__cppgm_exception_retain(nullptr);return 42;"),
        ("callback-drop", "__cppgm_exception_drop(nullptr);return 42;"),
        ("callback-rethrow", "__cppgm_exception_rethrow(nullptr);"),
        ("terminate", "std::terminate();"),
    ]:
        observe(name, include + "int main(){" + code + "}\n")
    for name, text in [
        ("extra-root", "inline int outside(){return __cppgm_uncaught_exceptions();}"),
        ("extra-member", "struct X{void f(){__cppgm_exception_drop(nullptr);}};"),
        ("factory-request", "template std::exception_ptr std::make_exception_ptr<int>(int) noexcept;"),
        ("extern-factory", "extern template std::exception_ptr std::make_exception_ptr<int>(int) noexcept;"),
        ("replacement", 'extern "C" int __cppgm_uncaught_exceptions() noexcept {return 42;}'),
    ]:
        observe(name, include + text + "\n" + entry)

    start = original.index("template<class E> exception_ptr make_exception_ptr")
    factory = original[start:original.index("\n}", start) + 2]
    for name, old, new in [
        ("wrong-linkage", 'extern "C"', 'extern "C++"'),
        ("weak-hook", "void __cppgm_exception_drop", "__attribute__((weak)) void __cppgm_exception_drop"),
        ("returns", "[[noreturn]] void __cppgm_exception_rethrow", "void __cppgm_exception_rethrow"),
        ("throwing-hook", "void __cppgm_exception_drop(void*) noexcept", "void __cppgm_exception_drop(void*)"),
        ("repeated-counter", "return __cppgm_uncaught_exceptions();",
                            "return __cppgm_uncaught_exceptions()+__cppgm_uncaught_exceptions();"),
        ("ignores-count", "return __cppgm_uncaught_exceptions();", "return 42;"),
        ("retain-guard", "if(primary_)__cppgm_exception_retain", "if(!primary_)__cppgm_exception_retain"),
        ("retain-other", "__cppgm_exception_retain(primary_);", "__cppgm_exception_retain(nullptr);"),
        ("retain-drop-swap", "__cppgm_exception_retain(primary_);", "__cppgm_exception_drop(primary_);"),
        ("missing-drop", "if(primary_)__cppgm_exception_drop(primary_);", ""),
        ("double-drop", "__cppgm_exception_drop(primary_);",
                        "__cppgm_exception_drop(primary_); __cppgm_exception_drop(primary_);"),
        ("copy-clear", "other.primary_=nullptr;", "primary_=nullptr;"),
        ("loses-held", "primary_(held)", "primary_(nullptr)"),
        ("uses-empty-copy", "exception_ptr copy(other);", "exception_ptr copy(nullptr);"),
        ("wrong-copy", "swap(copy);", "swap(*this);"),
        ("wrong-move", "static_cast<exception_ptr&&>(other)", "other"),
        ("self-guard", "this!=&other", "this==&other"),
        ("swap-lost", "other.primary_=t;", "other.primary_=primary_;"),
        ("swap-wrong", "a.swap(b);", "a.swap(a);"),
        ("test-reversed", "return primary_!=nullptr;", "return primary_==nullptr;"),
        ("compare-other", "a.primary_==b.primary_", "a.primary_==a.primary_"),
        ("wrong-current", "return exception_ptr(__cppgm_exception_current());", "return exception_ptr();"),
        ("raises-null", "__cppgm_exception_rethrow(p.primary_)", "__cppgm_exception_rethrow(nullptr)"),
        ("factory-input", "throw static_cast<const E&>(value);", "throw 42;"),
        ("factory-result", "catch(...){return current_exception();}", "catch(...){return exception_ptr();}"),
        ("partial", factory, ""),
    ]:
        check(old in original, name)
        variant = out / (name + ".hpp")
        edited = original.replace(old, new, 1)
        variant.write_text(edited)
        observe(name, f'#include "{variant.name}"\n' + entry)

    print("exception handle declaration cases:", len(observations) // 2)


if __name__ == "__main__":
    main()
