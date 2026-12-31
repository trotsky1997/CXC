#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check real callback declarations without licensing live type-erased storage."""

import argparse
from pathlib import Path
import re
import sys

from native_s40_check import NativeCheck, ROOT, require
from native_s40strict_extent_record_cli import MAIN, header_identity, only_main
from native_s40strict_span_inputs_cli import verify, exact_body
from native_s40strict_wide_string_cli import only_entry_and_ordering
from native_s40_current_posttoken_weak_exact_roles import Elf

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk

DIR = ROOT / "sdk/runtime/include/cx"
CORE = "copyable_enum_callback.hpp"
SLOT = "inline_object_slot.hpp"
TEXT = f"#include <cx/{CORE}>\n"
EXTRA = ("#include <cx/functional_core.hpp>\n#include <cx/floating_hash_core.hpp>\n"
         "#include <cx/text_hash_core.hpp>\n")
BODY = (DIR / CORE).read_text().replace("#pragma once", "").replace(f'"{SLOT}"', f'<cx/{SLOT}>')


def positives():
    yield "direct", TEXT
    yield "after", EXTRA + TEXT
    # All seven real transitive roots in the selected functional entry.
    # The facade and its additional class-template requests remain separate.
    yield "prelude", EXTRA + TEXT + "#include <cx/native_exception_base.hpp>\n#include <string>\n#include <string_view>\n"
    yield "before", TEXT + EXTRA + TEXT
    names = {"copyable_callback_detail", "copyable_throwing_enum_callback", "copyable_enum_callback",
             "valid_event", "Event", "Context", "RequireNoexcept", "owner", "Invoke", "invoke_fn",
             "copy_fn", "transfer_fn", "destroy_fn", "storage_type", "storage_", "object_", "invoke_",
             "copy_", "transfer_", "destroy_", "copy_target", "move_target", "destroy_target",
             "construct_target", "clear_metadata", "copy", "call", "source", "other", "Base", "result",
             "target", "try_invoke", "call_target", "object", "invoker", "reset", "try_copy_from"}
    yield "renamed", re.sub(r"\b\w+\b", lambda m: "Alt"+m[0] if m[0] in names else m[0], BODY)


def negatives():
    for name, old, new in (
            ("enum-predicate", "__is_enum(Event)", "__is_integral(Event)"),
            ("enum-false", ": false_type", ": true_type"),
            ("enum-partial", "Event,true>", "Event,false>"),
            ("enum-width", "std::uint8_t>", "std::int8_t>"),
            ("enum-other-width", "std::uint8_t>", "std::uint32_t>"),
            ("enum-project", "__underlying_type(Event)", "Event"),
            ("alias-param", "invoke_fn=Invoke", "invoke_fn=void*"),
            ("storage-kind", "storage_type = inline_slot_detail::storage", "storage_type = const inline_slot_detail::storage"),
            ("copy-signature", "const void*,storage_type&", "void*,storage_type&"),
            ("move-signature", "transfer_fn = void*(*)(void*", "transfer_fn = void*(*)(const void*"),
            ("destroy-signature", "void(*)(void*) noexcept", "void(*)(void*)"),
            ("extra-field", "destroy_fn destroy_;", "destroy_fn destroy_; int hidden_;"),
            ("mutable", "void* object_;", "mutable void* object_;"),
            ("store-access", "protected:", "public:"),
            ("copy-source", "const T*>(object)", "const T*>(nullptr)"),
            ("copy-value", "construct<T>(*source)", "construct<T>(source)"),
            ("copy-result", "return static_cast<void*>(destination.construct<T>(*source));", "return nullptr;"),
            ("move-read", "T* source = static_cast<T*>(object)", "T* source = static_cast<T*>(nullptr)"),
            ("move-argument", "cx::rt::move(*source)", "*source"),
            ("move-release", "storage_type::destroy(source);", ""),
            ("move-order", "storage_type::destroy(source);", "storage_type::destroy(result);"),
            ("move-result", "void*>(result)", "void*>(source)"),
            ("destroy-type", "destroy(static_cast<T*>(object))", "destroy(static_cast<Invoke*>(object))"),
            ("destroy-skip", "storage_type::destroy(static_cast<T*>(object));", ""),
            ("clear-object", "object_ = nullptr;", ""),
            ("clear-policy", "invoke_ = nullptr;", ""),
            ("clear-copy", "copy_ = nullptr;", ""),
            ("clear-transfer", "transfer_ = nullptr;", ""),
            ("clear-destroy", "destroy_ = nullptr;", ""),
            ("object-guard", "return object_;", "return nullptr;"),
            ("invoke-guard", "return invoke_;", "return *static_cast<Invoke*>(nullptr);"),
            ("construction-guard", "type_constraints<T>::validated", "type_constraints<F>::validated"),
            ("guard-disabled", "inline_slot_detail::type_constraints<T>::validated", "true"),
            ("copy-check", "noexcept(T(cx::rt::declval<const T&>()))", "true"),
            ("copy-reference", "const T&>()", "T&>()"),
            ("reuse", "if (object_) return false", "if (!object_) return false"),
            ("create", "storage_.construct<T>", "storage_.construct<F>"),
            ("forward", "forward<F>(target)", "forward<T>(target)"),
            ("publish", "static_cast<void*>(created)", "nullptr"),
            ("publish-call", "invoke_ = invoke;", "invoke_ = nullptr;"),
            ("publish-copy", "copy_ = &copy_target<T>", "copy_ = nullptr"),
            ("publish-transfer", "transfer_ = &move_target<T>", "transfer_ = nullptr"),
            ("publish-destroy", "destroy_ = &destroy_target<T>", "destroy_ = nullptr"),
            ("construct-result", "return true;", "return false;"),
            ("owner-default", "object_(nullptr),", ""),
            ("owner-null", ": owner() {}", "{}"),
            ("owner-assign", "operator=(const owner&) = delete", "operator=(const owner&) = default"),
            ("owner-dtor", "{ reset(); }", "{}"),
            ("owner-copy", "try_copy_from(other);", ""),
            ("owner-copy-default", ": owner() {\n        try_copy_from", "{\n        try_copy_from"),
            ("owner-move-test", "if (other.object_)", "if (!other.object_)"),
            ("owner-snapshot", "source = other.object_;", "source = object_;"),
            ("owner-release", "other.clear_metadata();", ""),
            ("owner-clear-order", "other.clear_metadata();\n            object_ = transfer(source,storage_);",
             "object_ = transfer(source,storage_); other.clear_metadata();"),
            ("owner-move-dest", "transfer(source,storage_)", "transfer(source,other.storage_)"),
            ("owner-move-copy", "copy_ = copy;", "copy_ = nullptr;"),
            ("owner-active", "return object_ != nullptr", "return object_ == nullptr"),
            ("self-check", "this == &source", "this != &source"),
            ("occupied", "|| object_ ||", "|| !object_ ||"),
            ("vacant", "|| !source.object_", "|| source.object_"),
            ("wrong-source", "source.copy_(source.object_", "source.copy_(object_"),
            ("wrong-policy", "invoke_ = source.invoke_", "invoke_ = invoke_"),
            ("reset-null", "if (object_) {", "if (!object_) {"),
            ("reset-shadow", "destroy_fn destroy = destroy_;\n            clear_metadata();\n            destroy(object);",
             "destroy_fn clear_metadata = destroy_; clear_metadata(); clear_metadata(object);"),
            ("reset-order", "clear_metadata();\n            destroy(object);",
             "destroy(object); clear_metadata();"),
            ("reset-argument", "destroy(object);", "destroy(object_);"),
            ("callback-default", "bool RequireNoexcept = true", "bool RequireNoexcept = false"),
            ("callback-base", ": private copyable_callback_detail", ": public copyable_callback_detail"),
            ("callback-signature", "int,Event,Context&", "int,Event,Context"),
            ("callback-flag", "noexcept(RequireNoexcept)", "noexcept(false)"),
            ("event-policy", "valid_event<Event>::value", "valid_event<Context>::value"),
            ("context", "!is_reference<Context>", "!is_reference<Event>"),
            ("base-alias", "using Base=copyable_callback_detail::owner<bool(*)(const void*,int,Event,Context&)",
             "using Base=copyable_callback_detail::owner<bool(*)(const void*,int,Event,Context)"),
            ("receiver", "(*static_cast<const T*>(object))", "(*static_cast<T*>(const_cast<void*>(object)))"),
            ("call-argument", ")(depth,event,context)", ")(0,event,context)"),
            ("call-noexcept", "context) noexcept(RequireNoexcept)", "context) noexcept"),
            ("probe-param", "declval<int&>()", "declval<int>()"),
            ("probe-boolean", "declval<Context&>())),bool>", "declval<Context&>())),int>"),
            ("probe-exception", "!RequireNoexcept ||", "RequireNoexcept ||"),
            ("call-address", "&call_target<T>", "nullptr"),
            ("callback-assign", "operator=(copyable_enum_callback&&) = delete",
             "operator=(copyable_enum_callback&&) = default"),
            ("callback-present", "object()!=nullptr", "object()==nullptr"),
            ("callback-reset", "Base::reset();", ""),
            ("callback-copy", "Base::try_copy_from(other)", "false"),
            ("remove", "remove_reference_t<F>", "F"),
            ("reference", "!is_reference<F>", "is_reference<F>"),
            ("constant", "!is_const<T>", "is_const<T>"),
            ("emplace", "return construct_target<T>(cx::rt::forward<F>(target))", "return false"),
            ("emplace-copy", "return construct_target<T>(target)", "return false"),
            ("const-copy", "emplace_copy(const T&", "emplace_copy(T&"),
            ("invoke-flag", "context) const noexcept(RequireNoexcept)", "context) const noexcept"),
            ("invoke-check", "if (!this->object())", "if (this->object())"),
            ("invoke-result", "result = value;", "result = false;"),
            ("invoke-commit", "const bool value =", "result = true; const bool value ="),
            ("throwing-alias", "Event,Context,false>", "Event,Context,true>")):
        require(old in BODY, name)
        yield name, BODY.replace(old, new, 1) + MAIN
    yield "no-alias", BODY[:BODY.rindex("template<class Event,class Context>")] + "}\n" + MAIN
    family = "cx::rt::copyable_callback_detail::"
    test = "cx::rt::copyable_enum_callback<Event,int>"
    yield "editor-owner", TEXT + "#include <string>\n" + (
        "template<class T>using Extra=" + family + "owner<std::string(*)(const void*,const T*)>;\n" + MAIN)
    for name, code in (
            ("event-request", "using A=" + family + "valid_event<int>;"),
            ("event-direct", "using A=" + family + "valid_event<int,false>;"),
            ("extra-partial", "namespace cx::rt::copyable_callback_detail {"
             "template<class T>struct valid_event<T,false>:true_type{};}"),
            ("owner-request", "using A=" + family + "owner<void*>;"),
            ("type-request", "using A=cx::rt::copyable_enum_callback<int,int>;"),
            ("alias-request", "using A=cx::rt::copyable_throwing_enum_callback<int,int>;"),
            ("alias-repeat", "template<class A,class B> using Extra=cx::rt::copyable_throwing_enum_callback<A,B>;"),
            ("guard-concrete", "using A=cx::rt::inline_slot_detail::type_constraints<int>;"),
            ("guard-repeat", "template<class T> void f(cx::rt::inline_slot_detail::type_constraints<T>*);"),
            ("address", f"enum class Event:std::uint8_t {{ok}};auto p=&{test}::reset;"),
            ("runtime", f"enum class Event:std::uint8_t {{ok}};void f(){{{test} c;c.reset();}}"),
            ("placement", "int n;void f(){::new(cx::rt::inline_slot_detail::placement_address{&n}) int(42);}"),
            ("unrelated", "void f(){throw 1;}")):
        yield name, TEXT + code + "\n" + MAIN
    fixture = ROOT / "dev/tests/fixtures/native_copyable_enum_callback"
    for name in ("main", "throwing_owner"):
        yield "live-"+name, (fixture / (name + ".cpp")).read_text()


def run(c):
    for name, prefix in positives():
        src = c.work / (name + ".cpp")
        src.write_text(prefix + MAIN)
        ordinary = c.compile_source(src, name + "-ordinary", course_object=True)
        obj, report, deps, diagnostics = [src.with_suffix(ext) for ext in (
            ".obj", ".safety.jsonl", ".deps.json", ".diag.json")]
        c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                     f"--diagnostic-facts={diagnostics}", "-c", src, "-o", obj])
        if TEXT in prefix:
            for facts in (deps, c.work / (name + "-ordinary.deps.json")):
                header_identity(c, facts, CORE)
        policy, s = sdk.strict_safety(report)
        rest = (sdk.strict_json(diagnostics), sdk.strict_json(deps), str(src), obj)
        if name == "prelude":
            lhs, rhs = [Elf(file.read_bytes()) for file in (ordinary, obj)]
            for image in (lhs, rhs):
                only_entry_and_ordering(image, name)
            same = exact_body(lhs.function("main", 1), rhs.function("main", 1))
        else:
            same = exact_body(only_main(ordinary), only_main(obj))
        require(sdk.checked_evidence(policy, s, *rest) and
                s["sourceFunctionsChecked"] == s["machineFunctions"] == 1 and
                not s["templateCallChecks"] and not s["objectCallChecks"] and
                same, name)
        for facts in (deps, c.work / (name + "-ordinary.deps.json")):
            header_identity(c, facts, SLOT)
        c.link_and_run(name + "-ordinary-run", [ordinary])
        c.link_and_run(name + "-strict-run", [obj])
    for name, source in negatives():
        verify(c, name, source, None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict callback declarations, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
