#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check a non-emitted pair of callback adapters and its exact additional keys."""

import argparse
from pathlib import Path
import re
import sys

from native_s40_check import NativeCheck, ROOT, require
from native_s40strict_callback_cli import TEXT, EXTRA, CORE, SLOT
from native_s40strict_extent_record_cli import MAIN, header_identity
from native_s40strict_span_inputs_cli import verify
from native_s40strict_wide_string_cli import only_entry_and_ordering
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk


# Independent SDK test declarations. Every include is unchanged. The
# general heap-backed and bounded inline families need separate proofs.
ADAPTERS = """\
#include <cx/copyable_enum_callback.hpp>
#include <cx/native_exception_base.hpp>
#include <string>
namespace std {
template<class Key> class Routed;
template<class Mode,class State> class Routed<bool(int,Mode,State&)> {
    using Storage=cx::rt::copyable_throwing_enum_callback<Mode,State>;
    Storage box;
public:
    Routed()noexcept=default;
    Routed(decltype(nullptr))noexcept {}
    Routed(const Routed& rhs)noexcept : box(rhs.box) {}
    Routed(Routed&& rhs)noexcept : box(cx::rt::move(rhs.box)) {}
    Routed& operator=(const Routed&)=delete;
    Routed& operator=(Routed&&)=delete;
    ~Routed()noexcept=default;
    template<class Input>
        requires(!cx::rt::is_same<cx::rt::remove_cvref_t<Input>,Routed>::value &&
                 !cx::rt::is_same<cx::rt::remove_cvref_t<Input>,decltype(nullptr)>::value)
    Routed(Input&& x)noexcept {
        using Value=cx::rt::remove_cvref_t<Input>;
        static_assert(!cx::rt::is_pointer<Value>::value);
        if constexpr(cx::rt::is_lvalue_reference<Input>::value) box.emplace_copy(x);
        else box.emplace(cx::rt::forward<Input>(x));
    }
    explicit operator bool()const noexcept {return static_cast<bool>(box);}
    bool operator()(int level,Mode m,State& state)const {
        bool answer=false;
        if(!box.try_invoke(answer,level,m,state))throw bad_function_call{};
        return answer;
    }
};
template<class Item> class Routed<string(const Item*)>
    : private cx::rt::copyable_callback_detail::owner<string(*)(const void*,const Item*)> {
    using Parent=cx::rt::copyable_callback_detail::owner<string(*)(const void*,const Item*)>;
    template<class Job> static string route(const void* p,const Item* token) {
        return (*static_cast<const Job*>(p))(token);
    }
public:
    Routed() noexcept=default;
    Routed(decltype(nullptr)) noexcept {}
    Routed(const Routed&) noexcept=default;
    Routed(Routed&&) noexcept=default;
    Routed& operator=(const Routed&)=delete;
    Routed& operator=(Routed&&)=delete;
    template<class Input>
        requires(!cx::rt::is_same<cx::rt::remove_cvref_t<Input>,Routed>::value &&
                 !cx::rt::is_same<cx::rt::remove_cvref_t<Input>,decltype(nullptr)>::value)
    Routed(Input&& x)noexcept {
        using Value=cx::rt::remove_cvref_t<Input>;
        static_assert(__is_class(Value)&&cx::rt::is_same<decltype(cx::rt::declval<const Value&>()(cx::rt::declval<const Item*&>())),string>::value);
        if constexpr(cx::rt::is_lvalue_reference<Input>::value)
            Parent::template construct_target<Value>(static_cast<const Value&>(x),&route<Value>);
        else Parent::template construct_target<Value>(cx::rt::forward<Input>(x),&route<Value>);
    }
    explicit operator bool() const noexcept {return this->object()!=nullptr;}
    string operator()(const Item* token) const {
        if(!this->object())throw bad_function_call{};
        return this->invoker()(this->object(),token);
    }
};
}
"""


def positives():
    yield "pair", ADAPTERS
    yield "group", EXTRA + TEXT + "#include <cx/native_exception_base.hpp>\n#include <string>\n#include <string_view>\n" + ADAPTERS
    pattern = r"\b(Routed|Input|State|Value|Mode|Parent|Item|Job|Storage|level|answer|token|box|rhs|route)\b"
    yield "rename", re.sub(pattern, r"own_\1", ADAPTERS)


def negatives():
    for name, old, new in (
        ("default", "class Key>", "class Key=void>"),
        ("signature", "Routed<bool(int,", "Routed<bool(long,"),
        ("context", "int,Mode,State&", "int,Mode,State"),
        ("width", "Routed<bool(int,", "Routed<int(int,"),
        ("mutable", "Storage box;", "mutable Storage box;"),
        ("member", "Storage box;", "Storage box; int more;"),
        ("signature-source", "<Mode,State>;", "<State,Mode>;"),
        ("alias-switch", "copyable_throwing_enum_callback<Mode,State>", "copyable_enum_callback<Mode,State>"),
        ("copy-source", "box(rhs.box)", "box(box)"),
        ("move-source", "cx::rt::move(rhs.box)", "rhs.box"),
        ("copy-ctor", ": box(rhs.box)", ""),
        ("reset", "Routed(decltype(nullptr))noexcept {}", "Routed(decltype(nullptr))noexcept {box.reset();}"),
        ("deleted", "Routed&&)=delete", "Routed&&)=default"),
        ("destroy", "~Routed()noexcept=default;", "~Routed()noexcept{}"),
        ("requires-null", ",decltype(nullptr)>::value", ",void>::value"),
        ("requires-ref", "remove_cvref_t<Input>,Routed", "remove_reference_t<Input>,Routed"),
        ("requires-self", "<Input>,Routed>", "<Input>,int>"),
        ("requires-and", ">::value &&", ">::value ||"),
        ("cvref", "Value=cx::rt::remove_cvref_t", "Value=cx::rt::remove_reference_t"),
        ("pointer", "!cx::rt::is_pointer<Value>", "!cx::rt::is_pointer<Input>"),
        ("bypass", "!cx::rt::is_pointer<Value>::value", "true"),
        ("lvalue", "is_lvalue_reference<Input>", "is_rvalue_reference<Input>"),
        ("if-runtime", "if constexpr(", "if ("),
        ("copy-lvalue", "box.emplace_copy(x)", "box.emplace(x)"),
        ("move-rvalue", "box.emplace(cx::rt::forward<Input>(x))", "box.emplace_copy(x)"),
        ("forward", "box.emplace(cx::rt::forward<Input>(x))", "box.emplace(cx::rt::forward<Value>(x))"),
        ("test", "static_cast<bool>(box)", "!static_cast<bool>(box)"),
        ("seed", "answer=false", "answer=true"),
        ("guard", "!box.try_invoke", "box.try_invoke"),
        ("event", "answer,level,m,state", "answer,level,Mode{},state"),
        ("depth", "answer,level,m,state", "answer,0,m,state"),
        ("result", "return answer;", "return false;"),
        ("failure", "throw bad_function_call{};", "throw bad_alloc{};"),
        ("throw", "throw bad_function_call{};", "return false;"),
        ("empty-call", "throw bad_function_call{};", "throw 1;"),
        ("spelling-signature", "Routed<string(const Item*)>", "Routed<string(Item*)>"),
        ("private", ": private cx::", ": public cx::"),
        ("spelling-base", "owner<string(*)(const void*,const Item*)>", "owner<string(*)(void*,const Item*)>"),
        ("spelling-alias", "using Parent=cx::rt::copyable_callback_detail::owner<string(*)(const void*,const Item*)>",
         "using Parent=cx::rt::copyable_callback_detail::owner<string(*)(const void*,Item*)>"),
        ("static-type", "route(const void* p,const Item*", "route(const void* p,Item*"),
        ("static-fn", "static_cast<const Job*>(p)", "static_cast<const Job*>(nullptr)"),
        ("static-arg", "(p))(token)", "(p))(nullptr)"),
        ("spelling-class", "__is_class(Value)", "__is_union(Value)"),
        ("spelling-result", "Item*&>())),string>", "Item*&>())),int>"),
        ("spelling-item", "const Item*&>()", "const Item*>()"),
        ("spelling-probe", "declval<const Value&>", "declval<Value&>"),
        ("spelling-target", "static_cast<const Value&>(x)", "static_cast<Value&>(x)"),
        ("spelling-store", "construct_target<Value>(static_cast", "construct_target<Input>(static_cast"),
        ("spelling-address", "&route<Value>", "nullptr"),
        ("spelling-read", "this->object()!=nullptr", "this->object()==nullptr"),
        ("spelling-guard", "!this->object()", "this->object()"),
        ("spelling-arg", "invoker()(this->object(),token)", "invoker()(this->object(),nullptr)"),
        ("spelling-object", "invoker()(this->object(),token)", "invoker()(nullptr,token)"),
    ):
        require(old in ADAPTERS, name)
        yield name, ADAPTERS.replace(old, new, 1) + MAIN
    for name, extra in (
        ("parser-demand", "enum class E:std::uint8_t {x};using A=std::Routed<bool(int,E,int&)>;"),
        ("editor-demand", "using A=std::Routed<std::string(const int*)>;"),
        ("alias-repeat", "template<class A,class B>using X=cx::rt::copyable_throwing_enum_callback<A,B>;"),
        ("storage-repeat", "template<class T>using X=cx::rt::copyable_callback_detail::owner<std::string(*)(const void*,const T*)>;"),
        ("concrete", "enum class E:std::uint8_t {x};int f(){std::Routed<bool(int,E,int&)> a;return bool(a);}"),
        ("address", "auto p=&std::Routed<std::string(const int*)>::operator();"),
        ("extra", "namespace std {template<class T>class Routed<T*>{};}"),
        ("external", "int f(){throw 1;}"),
    ):
        yield name, ADAPTERS + extra + "\n" + MAIN
    first, second = ADAPTERS.split("template<class Item> class Routed<", 1)
    yield "missing-editor", first + "}\n" + MAIN
    yield "missing-parser", first[:first.index("template<class Mode")] + "template<class Item> class Routed<" + second + MAIN


def run(c):
    for label, text in positives():
        src = c.work / (label + ".cpp")
        src.write_text(text + MAIN)
        ordinary = c.compile_source(src, label + "-ordinary", course_object=True)
        obj, report, dep, diag = [src.with_suffix(ext) for ext in (
            ".obj", ".safety.jsonl", ".deps.json", ".diag.json")]
        c.run(label, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={dep}",
                      f"--diagnostic-facts={diag}", "-c", src, "-o", obj])
        for facts in (dep, c.work / (label + "-ordinary.deps.json")):
            for header in (CORE, SLOT, "native_exception_base.hpp", "native_char_string.hpp"):
                header_identity(c, facts, header)
        policy, s = sdk.strict_safety(report)
        require(sdk.checked_evidence(policy, s, sdk.strict_json(diag), sdk.strict_json(dep), str(src), obj)
                and s["machineFunctions"] == s["sourceFunctionsChecked"] == 1
                and not s["templateCallChecks"] and not s["objectCallChecks"], label)
        lhs, rhs = [Elf(file.read_bytes()) for file in (ordinary, obj)]
        for image in (lhs, rhs):
            only_entry_and_ordering(image, label)
        require(exact_body(lhs.function("main", 1), rhs.function("main", 1)), label)
        c.link_and_run(label + "-ordinary-run", [ordinary])
        c.link_and_run(label + "-strict-run", [obj])
    for label, text in negatives():
        verify(c, label, text, None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict inline callback adapters, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
