#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Bind shared-control declarations, requests and absence of emitted definitions."""
import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path

from native_strict_new_types_cli import check, loadable

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
from native_self_bootstrap import checked_shared_declarations


def verify_counts(summary):
    require = checked_shared_declarations
    check(require(summary) and not require(dict(summary, dormantSharedExtra=0)) and
          not require(dict(summary, emptyTranslationUnit=True)), "shared owner report")
    for key in summary:
        if not key.startswith(("dormantCount", "dormantShared")):
            continue
        check(not require({k: v for k, v in summary.items() if k != key}), key)
        for bad in (True, -1, "0", summary[key] + 1):
            check(not require({**summary, key: bad}), key)
    no_counts = dict.fromkeys((k for k in summary if k.startswith("dormantCount")), 0)
    no_owners = dict.fromkeys((k for k in summary if k.startswith("dormantShared")), 0)
    check(not require({**summary, **no_counts}), "owners without counters")
    check(require({**summary, **no_owners}) and require({**summary, **no_owners, **no_counts}), "count only")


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
        runtime = lib / "freestanding-fs-paths/include"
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
    header = runtime / "cx/native_shared_ptr.hpp"
    counter = runtime / "cx/native_shared_count.hpp"
    allocator = (memory if opt.root else runtime) / "cx/native_allocator.hpp"
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *flags]
    observations = {}
    include = "#include <cx/native_shared_ptr.hpp>\n"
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
        keys = ("Functions", "Edges", "Links", "Atomics", "Callbacks", "NotLowered", "LimitAbsent")
        check(tuple(summary["dormantCount"+k] for k in keys) == (12, 9, 8, 4, 2, 12, 1)
              and not summary["abiCalls"], name)
        keys = ("Functions", "Formations", "Requests", "AliasRequests", "NotLowered")
        check(tuple(summary["dormantShared"+k] for k in keys) == (71, 15, 53, 11, 71), name)
        verify_counts(summary)
        check(loadable(products[0]) == loadable(products[1]), name)
        data = json.loads(deps.read_text())
        check(data["accepted"] and data["complete"] and data["target"] == "linux-x64", name)
        files = {Path(r["path"]).resolve(): r["sha256"] for r in data["inputs"]}
        for f in (source, *requires):
            check(files.get(f.resolve()) == hashlib.sha256(f.read_bytes()).hexdigest(), (name, f))

    tag = ("_ZSt8in_place",)
    required = (header, counter, allocator)
    observe("shared", include + entry, positive=True, requires=required)
    observe("twice", include*2 + entry, positive=True, requires=required)
    observe("no-eh", include + entry, positive=True, requires=required, exceptions=False)
    observe("allocator-peer", include+"using A=std::allocator<char>;\n"+entry, positive=True, requires=required)
    whole = "#include <memory>\n"
    observe("memory", whole + entry, positive=True, requires=required+(memory/"memory",), tags=tag)
    for n, neighbor, tags in [
        ("count", "#include <cx/native_shared_count.hpp>\n", ()),
        ("all", whole, tag),
        ("unique", "#include <cx/native_unique_ptr.hpp>\n", tag),
        ("mixed", whole+"#include <exception>\n#include <new>\n#include <optional>\n",
         tag+("_ZSt7nothrow", "_ZSt7nullopt")),
    ]:
        observe(n+"-first", neighbor + include + entry, positive=True, requires=required, tags=tags)
        observe(n+"-last", include + neighbor + entry, positive=True, requires=required, tags=tags)

    observe("count-before-memory", "#include <cx/native_shared_count.hpp>\n"+whole+entry,
            positive=True, requires=required+(memory/"memory",), tags=tag)
    original = header.read_text().replace('#include "native_shared_count.hpp"', '#include <cx/native_shared_count.hpp>')
    alternate = out / "other.hpp"
    alternate.write_text(original.replace("shared_ptr", "share").replace("weak_ptr", "observer")
                         .replace("enable_shared_from_this", "associate_self").replace("make_shared", "build")
                         .replace("view_", "v_").replace("group_", "g_").replace("adopt", "take_once")
                         .replace("accepts_pointer", "accept_address").replace("bind_owner", "assign_handle"))
    observe("relocated", '#include "other.hpp"\n'+entry, positive=True, requires=(alternate, counter, allocator))

    for name, body in [
        ("owner", "std::shared_ptr<int> p;"),
        ("observer", "std::weak_ptr<int> p;"),
        ("managed", "std::shared_ptr<int> p(new int(42));"),
        ("make", "auto p=std::make_shared<int>(42);"),
        ("copy", "std::shared_ptr<int> p;auto q=p;"),
        ("assign", "std::shared_ptr<int> p,q;q=p;"),
        ("query", "std::shared_ptr<int> p;return p.use_count();"),
        ("observe", "std::shared_ptr<int> p;std::weak_ptr<int> q(p);"),
        ("lock", "std::weak_ptr<int> p;auto q=p.lock();"),
        ("convert", "std::shared_ptr<int> p;std::shared_ptr<const int> q(p);"),
        ("reset", "std::shared_ptr<int> p;p.reset();"),
        ("cast", "std::shared_ptr<int> p;auto q=std::static_pointer_cast<const int>(p);"),
        ("compare", "std::shared_ptr<int> p;return p==nullptr;"),
        ("factory-address", "auto p=&std::make_shared<int>;"),
        ("getter-address", "auto p=&std::shared_ptr<int>::get;"),
        ("try-lock-address", "auto p=&std::weak_ptr<int>::lock;"),
    ]:
        observe("use-"+name, include+"int main(){"+body+"return 42;}\n")
    detail = "cx::rt::native_shared_detail::"
    for name, declaration in [
        ("concrete", "using A=std::shared_ptr<int>;"),
        ("repeat", "template<class T> using A=std::shared_ptr<T>;"),
        ("observer", "using W=std::weak_ptr<int>;"),
        ("self", "using S=std::enable_shared_from_this<int>;"),
        ("block", "using X="+detail+"block<int>;"),
        ("external", "using X="+detail+"external<int>;"),
        ("test", "using X="+detail+"implicit_pointer<const int,int>;"),
        ("extra-alias", "template<class T>struct X{template<class U,class="+detail+"implicit_pointer<T,U>>void f();};"),
        ("explicit", "template class std::weak_ptr<int>;"),
        ("extern", "extern template class std::weak_ptr<int>;"),
        ("layout", "static_assert(sizeof(std::shared_ptr<int>)==16);"),
        ("free", "bool unused(std::shared_ptr<int> p){return p.get()!=nullptr;}"),
        ("peer", "namespace std {template<class T> class shared_ptr;}"),
    ]:
        observe("request-"+name, include + declaration + "\n" + entry)

    # Every edit must first compile in ordinary mode. Use a distinct source
    # and fresh output for each to detect accidental acceptance or residue.
    for name, old, new in [
        ("implicit", "accepts_pointer<To>", "accepts_pointer<From>"),
        ("accept-pointer", "accepts_pointer(To*)", "accepts_pointer(const To*)"),
        ("adoption", "object(p)", "object(nullptr)"),
        ("external-callback", "&external::reclaim_block", "&external::dispose_object"),
        ("external-delete", "delete static_cast<external*>(base)->object", "delete[] static_cast<external*>(base)->object"),
        ("external-twice", "delete static_cast<external*>(base);", "delete static_cast<external*>(base);delete base;"),
        ("no-external-drop", "delete static_cast<external*>(base)->object;", ""),
        ("inline-callback", "&block::dispose_object", "&block::reclaim_block"),
        ("alignment", "alignof(T)<=16", "alignof(T)<=32"),
        ("block-cv", "is_same<T,cx::rt::remove_cv_t<T>>", "is_same<T,T>"),
        ("block-bound", "bytes[sizeof(T)]", "bytes[sizeof(T)+1]"),
        ("block-unsigned", "unsigned char bytes", "signed char bytes"),
        ("block-offset", "static_cast<void*>(bytes)", "static_cast<void*>(bytes+1)"),
        ("block-args", "T(cx::rt::forward<Args>(args)...)", "T()"),
        ("block-empty", "object(nullptr)", "object(0)"),
        ("block-dtor", "static_cast<block*>(base)->object->~T();", ""),
        ("block-leak", "traits::deallocate(allocator,owned,1);", ""),
        ("block-extent", "traits::deallocate(allocator,owned,1);", "traits::deallocate(allocator,owned,2);"),
        ("block-sequence", "traits::destroy(allocator,owned);\n        traits::deallocate(allocator,owned,1);",
         "traits::deallocate(allocator,owned,1);\n        traits::destroy(allocator,owned);"),
        ("owner-field", "T* view_=nullptr", "const T* view_=nullptr"),
        ("owner-default", "control* group_=nullptr", "control* group_=0"),
        ("owner-adopt", "view_(view),group_(group)", "view_(nullptr),group_(group)"),
        ("owner-new", "external<U>(source)", "external<U>(nullptr)"),
        ("owner-bind", "bind_self(source);", ""),
        ("owner-rollback", "delete source;", ""),
        ("owner-rethrow", "delete source;\n            throw;", "delete source;"),
        ("owner-requires", "__is_object(U)", "__is_void(U)"),
        ("owner-sfinae", "implicit_pointer<T,U>", "implicit_pointer<U,T>"),
        ("owner-array", "array_type<U>::value", "array_type<T>::value"),
        ("owner-retain", "!group_->strong.try_retain()", "group_->strong.try_retain()"),
        ("owner-weak", "!group_->strong.try_retain()", "!group_->observers.try_retain()"),
        ("owner-release", "current->release();", "current->unobserve();"),
        ("owner-detach", "group_=nullptr;\n        view_=nullptr;", "view_=nullptr;\n        group_=nullptr;"),
        ("owner-copy", "{retain();}", "{}"),
        ("owner-alias", "view_(alias)", "view_(nullptr)"),
        ("owner-move", "source.view_=nullptr;source.group_=nullptr;", "source.view_=nullptr;"),
        ("owner-drop", "~shared_ptr() noexcept {release();}", "~shared_ptr() noexcept {}"),
        ("owner-transfer", "shared_ptr(source).swap(*this)", "shared_ptr().swap(*this)"),
        ("owner-null-reset", "{reset();return *this;}", "{return *this;}"),
        ("owner-reset", "shared_ptr(p).swap(*this)", "shared_ptr().swap(*this)"),
        ("owner-swap", "other.group_=c;", "other.group_=nullptr;"),
        ("owner-view", "get() const noexcept {return view_;}", "get() const noexcept {return nullptr;}"),
        ("owner-bool", "view_!=nullptr", "view_==nullptr"),
        ("owner-count", "strong.count()", "observers.count()"),
        ("owner-cast", "value,static_cast<T*>(value.get())", "value,nullptr"),
        ("owner-adjust", "move(value),view", "move(value),nullptr"),
        ("observer-strong", "if(group_)group_->observe();", "if(group_)group_->release();"),
        ("observer-acquire", "auto hold=source.lock();", "auto hold=source;"),
        ("observer-address", "view_=hold.get();", "view_=nullptr;"),
        ("observer-move", "weak_ptr(source) {source.reset();}", "weak_ptr(source) {}"),
        ("observer-release", "group_->unobserve();", "group_->release();"),
        ("observer-reset", "weak_ptr().swap(*this)", "weak_ptr(*this).swap(*this)"),
        ("observer-expired", "use_count()==0", "use_count()!=0"),
        ("observer-revive", "group_&&group_->strong.try_retain()", "group_||group_->strong.try_retain()"),
        ("observer-alias", "view_,group_,typename", "nullptr,group_,typename"),
        ("hook", "return base;", "return nullptr;"),
        ("hook-bind", "if(source)__cx_shared_base", "if(!source)__cx_shared_base"),
        ("hook-const", "const_cast<Raw*>(object)", "static_cast<Raw*>(object)"),
        ("hook-expired", "if(weak_.expired())", "if(!weak_.expired())"),
        ("hook-throw", "if(!result)throw", "if(result)throw"),
        ("hook-type", "throw bad_weak_ptr();", "throw exception();"),
        ("hook-copy", "return acquire();", "return {};"),
        ("hook-weak", "return weak_;", "return {};"),
        ("factory-allocate", "traits::allocate(allocator,1)", "traits::allocate(allocator,2)"),
        ("factory-construct", "traits::construct(allocator,owned,", "traits::construct(allocator,nullptr,"),
        ("factory-reclaim", "traits::deallocate(allocator,owned,1);\n        throw;",
         "traits::deallocate(allocator,owned,2);\n        throw;"),
        ("factory-bind", "result.bind_self(owned->object);", ""),
        ("factory-view", "result(owned->object,owned,", "result(nullptr,owned,"),
        ("compare", "a.get() == b.get()", "a.get() != b.get()"),
        ("null-order", "return !value;", "return !!value;"),
    ]:
        check(old in original, name)
        variant = out / ("variant-"+name+".hpp")
        variant.write_text(original.replace(old, new, 1))
        observe("edit-"+name, f'#include "{variant.name}"\n' + entry)
    print("closed shared-owner declaration cases", len(observations)//2)


if __name__ == "__main__":
    main()
