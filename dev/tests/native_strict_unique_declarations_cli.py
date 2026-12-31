#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check non-emitted raw-owner declarations, their actual requests and lifetime refusals."""
import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path

from native_strict_new_types_cli import check, loadable

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
from native_self_bootstrap import checked_unique_declarations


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
    header = (memory if opt.root else runtime) / "cx/native_unique_ptr.hpp"
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *flags]
    observations = {}
    include = "#include <cx/native_unique_ptr.hpp>\n"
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
        check(tuple(summary[k] for k in ("dormantUniqueFunctions", "dormantUniqueFormations",
                                         "dormantUniqueKeys", "dormantUniqueNotLowered")) == (36, 8, 10, 36)
              and not summary["abiCalls"], name)
        check(checked_unique_declarations(summary) and
              not checked_unique_declarations(dict(summary, dormantUniqueExtra=1)) and
              not checked_unique_declarations(dict(summary, emptyTranslationUnit=True)), name)
        for k in (key for key in summary if key.startswith("dormantUnique")):
            check(not checked_unique_declarations({field: v for field, v in summary.items() if field != k}), k)
            for value in (True, float(summary[k]), 0, summary[k] - 1):
                check(not checked_unique_declarations({**summary, k: value}), k)
        check(loadable(products[0]) == loadable(products[1]), name)
        data = json.loads(deps.read_text())
        check(data["accepted"] and data["complete"] and data["target"] == "linux-x64", name)
        files = {Path(r["path"]).resolve(): r["sha256"] for r in data["inputs"]}
        for f in (source, *requires):
            check(files.get(f.resolve()) == hashlib.sha256(f.read_bytes()).hexdigest(), (name, f))

    required = (header, header.with_name("native_allocator.hpp"), runtime / "cx/inline_object_slot.hpp")
    tag = ("_ZSt8in_place",)
    observe("unique", include + entry, positive=True, requires=required, tags=tag)
    observe("allocator-peer", include + "using A=std::allocator<char>;\n" + entry,
            positive=True, requires=required, tags=tag)
    observe("twice", include + include + entry, positive=True, requires=required, tags=tag)
    observe("without-exceptions", include + entry, positive=True, exceptions=False, requires=required, tags=tag)
    for peer, tags in [
        ("new", ("_ZSt7nothrow",)),
        ("optional", ("_ZSt7nullopt",)),
        ("exception", ()),
    ]:
        extra = "#include <" + peer + ">\n"
        observe(peer+"-first", extra + include + entry, positive=True, requires=required, tags=tag+tags)
        observe(peer+"-last", include + extra + entry, positive=True, requires=required, tags=tag+tags)
    extras = "#include <exception>\n#include <optional>\n#include <new>\n"
    observe("stack", extras + include + entry, positive=True,
            requires=required, tags=tag+("_ZSt7nullopt", "_ZSt7nothrow"))
    observe("stack-reverse", include + extras + entry, positive=True,
            requires=required, tags=tag+("_ZSt7nullopt", "_ZSt7nothrow"))

    original = header.read_text()
    alternate = out / "other.hpp"
    alternate.write_text(original.replace("native_unique_detail", "misc")
                          .replace("unique_ptr", "exclusive").replace("default_delete", "dispose")
                          .replace("make_unique", "construct_only").replace("pointer_", "p_")
                          .replace("deleter_", "d_").replace("callback", "cleanup")
                          .replace("release", "yield_pointer").replace("reset", "install")
                          .replace("previous", "saved").replace("other", "source"))
    observe("relocated", '#include "other.hpp"\n' + entry, positive=True,
            requires=(alternate, *required[1:]), tags=tag)
    for name, code in [
        ("allocate", "std::allocator<char> a; return a.allocate(1)?42:0;"),
        ("storage", "std::unique_ptr<int> p;return 42;"),
        ("observer", "std::unique_ptr<int> p;return p.get()?1:42;"),
        ("move", "std::unique_ptr<int> p; auto q=static_cast<std::unique_ptr<int>&&>(p);return q?1:42;"),
        ("address", "int n=42;return *std::addressof(n);"),
        ("raw", "int n=42;return *std::to_address(&n);"),
        ("trait", "int n=42;return *std::pointer_traits<int*>::pointer_to(n);"),
        ("delete", "std::default_delete<int> d; d(nullptr); return 42;"),
        ("reset", "std::unique_ptr<int> p; p.reset(); return 42;"),
        ("release", "std::unique_ptr<int> p;return p.release()?1:42;"),
        ("swap", "std::unique_ptr<int> p,q; std::swap(p,q); return 42;"),
        ("factory", "auto p=std::make_unique<int>(42);return *p;"),
        ("callback", "std::unique_ptr<int,int(*)(int*)> p(nullptr,nullptr);return 42;"),
        ("abi", "return sizeof(std::unique_ptr<int>)?42:1;"),
        ("symbol", "auto p=&std::to_address<int>;return p?42:1;"),
        ("member-symbol", "auto p=&std::unique_ptr<int>::get;return 42;"),
    ]:
        observe("use-"+name, include + "int main(){" + code + "}\n")
    detail = "cx::rt::native_unique_detail::"
    for name, code in [
        ("owner", "using owner=std::unique_ptr<int>;"),
        ("deleter", "using deleter=std::default_delete<int>;"),
        ("traits", "using traits=std::pointer_traits<int*>;"),
        ("address", "using ret=decltype(std::addressof(cx::rt::declval<int&>()));"),
        ("array", "using array="+detail+"array_type<int[]>;"),
        ("bare", "using deleter_key="+detail+"raw_deleter_pointer<long,int>;"),
        ("function", "using f="+detail+"callback<int(*)(int*),int>;"),
        ("concept", "static_assert("+detail+"swappable_deleter<int*>);"),
        ("external", "extern template class std::default_delete<int>;"),
        ("definition", "template struct std::default_delete<int>;"),
        ("function-template", "template int* std::to_address<int>(int*) noexcept;"),
        ("trait-duplicate", "template<class T> using test="+detail+"array_type<T>;"),
        ("test-duplicate", "template<class T, class D> using ptr=std::unique_ptr<T,D>;"),
        ("factory-result", "using ptr=decltype(std::make_unique<int>());"),
    ]:
        observe("request-"+name, include+code+"\n"+entry,
                reason="unique ownership request" if name in ("owner", "function", "array", "bare") else "")
    observe("unknown-swap", "namespace std {void swap(int&, int&) noexcept;}\n"+include+entry)
    observe("forward-needs-proof", include + "using A=std::shared_ptr<int>;\n" + entry)
    start = original.index("template<class T,class... Args> unique_ptr<T> make_unique")
    stop = original.index("// Shared lifetime", start)
    incomplete = out / "incomplete.hpp"
    incomplete.write_text(original[:start] + original[stop:])
    observe("missing-factory", '#include "incomplete.hpp"\n'+entry,
            reason="unique ownership request")

    # Each variant must compile successfully in ordinary mode. The Strict
    # rejection therefore exercises the independent declaration proof.
    for name, old, new in [
        ("callback-order", "callback<int(*)(T*),T>", "callback<int(*)(T*,T*),T>"),
        ("callback-signature", "callback<int(*)(T*),T>", "callback<unsigned(*)(T*),T>"),
        ("callback-qualifier", "void(*)(T*) noexcept,T>", "void(*)(const T*) noexcept,T>"),
        ("callback-base", "callback<void(*)(T*),T> : true_type", "callback<void(*)(T*),T> : false_type"),
        ("callback-extra", "using std::swap;", "template<class T> struct callback<T*,T>:true_type{}; using std::swap;"),
        ("swap-constraint", "swap(a,b) } noexcept", "swap(a,b) }"),
        ("swap-arguments", "{ swap(a,b) }", "{ swap(a,a) }"),
        ("swap-bridge", "swap(left,right);", "swap(right,right);"),
        ("array-guard", "array_type<T[]> : true_type", "array_type<T[]> : false_type"),
        ("discard-member", "void_t<typename D::pointer>", "void_t<typename D::value>"),
        ("discard-base", "is_same<typename D::pointer,T*>", "is_same<typename D::pointer,T>"),
        ("discard-fallback", "class=void> struct raw", "class=int> struct raw"),
        ("raw-address", "return __builtin_addressof(object);", "return &object;"),
        ("raw-trait", "using element_type=T;", "using element_type=T*;"),
        ("rebind", "using rebind=U*;", "using rebind=T*;"),
        ("pointer-to", "return std::addressof(value);", "return &value;"),
        ("identity", "return pointer;", "return nullptr;"),
        ("delete-form", "delete pointer;", "delete[] pointer;"),
        ("delete-bound", "alignof(T)<=16", "alignof(T)<=32"),
        ("delete-complete", "sizeof(T)>0", "sizeof(T)>=0"),
        ("delete-conversion", "__is_convertible(U*,T*)", "__is_convertible(T*,U*)"),
        ("default-form", "class D=default_delete<T>", "class D=default_delete<T*>"),
        ("owner-deleter", "D deleter_;", "T deleter_;"),
        ("owner-pointer", "T* pointer_;", "D* pointer_;"),
        ("owner-access", "T* pointer_;", "public: T* pointer_;"),
        ("owner-reference", "!cx::rt::is_reference<D>::value", "cx::rt::is_reference<D>::value"),
        ("owner-call", "declval<T*>()", "declval<T>()"),
        ("owner-destruction", "__is_nothrow_destructible(D)", "__is_nothrow_destructible(T)"),
        ("owner-guard", "!cx::rt::is_pointer<D>::value ||", "!cx::rt::is_pointer<D>::value &&"),
        ("parameter-trait", "requires (!cx::rt::is_pointer<D>::value)",
         "requires (!cx::rt::is_reference<D>::value)"),
        ("parameter", "template<class U=D>", "template<class U=T>"),
        ("explicit", "explicit unique_ptr(pointer value)", "unique_ptr(pointer value)"),
        ("copied-deleter", "deleter_(deleter)", "deleter_()"),
        ("moved-deleter", "move(deleter)", "move(value)"),
        ("initialize", "pointer_(value)", "pointer_(nullptr)"),
        ("reorder", "deleter_(),pointer_(value)", "pointer_(value),deleter_()"),
        ("copyable", "unique_ptr(const unique_ptr&)=delete;", "unique_ptr(const unique_ptr&) {}"),
        ("move-noexcept", "noexcept(D(cx::rt::declval<D&&>()))", "noexcept(D())"),
        ("release-on-move", "pointer_(other.release())", "pointer_(other.get())"),
        ("other-deleter", "move(other.get_deleter())", "move(other.get())"),
        ("move-self", "this!=&other", "this==&other"),
        ("deleter-before-reset", "reset(other.release());\n            deleter_=cx::rt::move(other.deleter_);",
         "deleter_=cx::rt::move(other.deleter_);\n            reset(other.release());"),
        ("convert-move", "__is_nothrow_constructible(D,E&&)", "__is_nothrow_constructible(E,D&&)"),
        ("convert-assign", "__is_nothrow_assignable(D&,E&&)", "__is_nothrow_assignable(E&,D&&)"),
        ("drop", "~unique_ptr() noexcept { reset(); }", "~unique_ptr() noexcept { release(); }"),
        ("get", "return pointer_;", "return nullptr;"),
        ("dereference", "return *pointer_;", "return pointer_[1];"),
        ("bool", "return pointer_!=nullptr;", "return pointer_==nullptr;"),
        ("swap-self", "this==&other", "this!=&other"),
        ("swap-lost", "other.pointer_=prior;", "other.pointer_=pointer_;"),
        ("exchange", "exchange_deleters(deleter_,other.deleter_)", "exchange_deleters(deleter_,deleter_)"),
        ("release-lost", "pointer_=nullptr;", "pointer_=previous;"),
        ("release-result", "return previous;", "return pointer_;"),
        ("destructive-reset", "if(next==pointer_) return;", "if(next==pointer_){release();return;}"),
        ("reset-default", "pointer next=nullptr", "pointer next=0"),
        ("reset-self", "next==pointer_", "next!=pointer_"),
        ("reset-order", "pointer_=next;\n        if(previous) deleter_(previous);",
         "if(previous) deleter_(previous);\n        pointer_=next;"),
        ("reset-live", "if(previous) deleter_", "if(next) deleter_"),
        ("reset-target", "deleter_(previous);", "deleter_(next);"),
        ("swap-transport", "left.swap(right);", "left.swap(left);"),
        ("observer", "return !owner;", "return owner;"),
        ("factory-forward", "new T(cx::rt::forward<Args>(args)...)", "new T(args...)"),
        ("factory", "new T(cx::rt::forward<Args>(args)...)", "new T()"),
        ("factory-alignment", "alignof(T)<=16,\"selected make_unique", "alignof(T)<=32,\"selected make_unique"),
    ]:
        check(old in original, name)
        variant = out / ("variant-"+name+".hpp")
        variant.write_text(original.replace(old, new, 1))
        observe("change-"+name, f'#include "{variant.name}"\n' + entry)
    print("unique declarations", len(observations)//2)


if __name__ == "__main__":
    main()
