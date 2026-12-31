#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Audit forward template identities and the real Native diagnostic owner interface."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require
from native_s40strict_interfaces_cli import MAIN, probe

FWD = "#include <cx/native_string_fwd.hpp>\n"
ABI = "#include <cx/native_stdexcept_abi.hpp>\n"
SOURCE = ROOT / "sdk/runtime/include/cx"
POLICY = """namespace payload {
template<class E> class Heap;
template<class E> struct Unit;
template<class E,class H,class K> class Handle;
using Text=Handle<char,Heap<char>,Unit<char>>;
}
"""
RENAMED = """#include <cstddef>
namespace payload {
struct Buffer;
class Message {
    Buffer* storage_;
public:
    explicit Message(const char* ptr);
    Message(const char* ptr,std::size_t limit);
    Message(const Message&) noexcept;
    Message& operator=(const Message&) noexcept;
    ~Message() noexcept;
    const char* reason()const noexcept;
};
}
"""


def mutated(text, before, after):
    require(text.count(before) == 1, before)
    return text.replace(before, after)


def variants():
    for name, old, new in (
        ("primary-default", "class E> class Heap", "class E=int> class Heap"),
        ("later-default", "using Text=", "template<class T=int> class Heap; using Text="),
        ("duplicate", "struct Unit;", "struct Unit; template<class E> struct Unit;"),
        ("pointer", "Heap<char>", "Heap<char*>"),
        ("wrong-unit", "Unit<char>", "Unit<wchar_t>"),
        ("two-heaps", "Unit<char>", "Heap<char>"),
        ("qualified-element", "Handle<char,", "Handle<const char,"),
        ("policy-cv", "Unit<char>", "const Unit<char>"),
        ("alias-cv", "Text=Handle", "Text=const Handle"),
        ("wrong-rank", "Handle<char,", "Handle<short,"),
        ("address", "Unit<char>>;", "Unit<char>>*;"),
        ("typedef", "using Text=Handle<char,Heap<char>,Unit<char>>;",
         "typedef Handle<char,Heap<char>,Unit<char>> Text;"),
    ):
        yield name, mutated(POLICY, old, new) + MAIN
    for name, addition in (
        ("policy-hit", "int probe(payload::Heap<char>*);"),
        ("policy-other", "int probe(payload::Heap<int>*);"),
        ("full-hit", "int probe(payload::Handle<char,payload::Heap<char>,payload::Unit<char>>*);"),
        ("complete", "namespace payload {template<class E>class Heap{int n;};}"),
        ("specialized", "namespace payload {template<> class Heap<char>{public:int n;};}"),
    ):
        yield name, POLICY + addition + "\n" + MAIN
    for name, text in (
        ("pack", "template<class... E> class A;"),
        ("nontype", "template<unsigned N> struct Channels;"),
        ("constraint", "template<class T> requires true class Slot;"),
        ("too-many", "template<class E,class F,class G,class H,class I>class Again;"),
        ("dependent", "template<class T>struct A; template<class T>int take(A<T>*);"),
    ):
        yield name, "namespace sample {" + text + "}\n" + MAIN
    for name, old, new in (
        ("owner-cv", "Buffer* storage_", "const Buffer* storage_"),
        ("owner-raw", "Buffer* storage_", "int* storage_"),
        ("owner-leak", "Buffer* storage_", "public: Buffer* storage_"),
        ("owner-narrow", "std::size_t limit", "unsigned limit"),
        ("owner-implicit", "explicit Message", "Message"),
        ("owner-default", "std::size_t limit", "std::size_t limit=1"),
        ("owner-nonconst-copy", "Message(const Message&)", "Message(Message&)"),
        ("owner-assignment", "Message& operator", "Message operator"),
        ("owner-throws", "operator=(const Message&) noexcept", "operator=(const Message&)"),
        ("owner-lazy-default", "Buffer* storage_;", "Buffer* storage_=nullptr;"),
        ("owner-output", "const char* reason", "char* reason"),
    ):
        yield name, mutated(RENAMED, old, new) + MAIN
    complete = (SOURCE / "native_stdexcept_abi.hpp").read_text()
    for name, old, new in (
        ("private-base", "class logic_error : public exception", "class logic_error : private exception"),
        ("empty-copy", "logic_error(const logic_error&)", "logic_error(logic_error&)"),
        ("no-throw", "invalid_argument(const invalid_argument&) noexcept", "invalid_argument(const invalid_argument&)"),
        ("message-pointer", "message_owner message_;\n    logic_error", "message_owner* message_;\n    logic_error"),
        ("string-by-value", "inline explicit runtime_error(const string&);", "inline explicit runtime_error(string);"),
        ("hidden", "inline explicit overflow_error", "private: inline explicit overflow_error"),
        ("undesired", "explicit length_error(const char*);", "explicit length_error(char*);"),
    ):
        yield name, mutated(complete, old, new) + MAIN
    yield "wrapper-use", ABI + 'int main(){std::logic_error e("no");return 42;}\n'
    yield "storage-use", ABI + 'int main(){cx::rt::native_exception_detail::message_owner h("x");return 42;}\n'
    yield "alias-demand", ABI + "int consume(std::string& x){return 42;}\n" + MAIN
    yield "later-body", ABI + "namespace std { inline logic_error::logic_error(const string&) : logic_error(\"x\") {} }\n" + MAIN


def physical(check, label, text, *required):
    probe(check, label, text)
    facts = json.loads((check.work / (label + ".deps.json")).read_text())
    for name in required:
        row, = [row for row in facts["inputs"] if Path(row["path"]).name == name]
        require(hashlib.sha256(Path(row["path"]).read_bytes()).hexdigest() ==
                row["sha256"] == hashlib.sha256((SOURCE / name).read_bytes()).hexdigest(), row)


def run(check):
    physical(check, "actual-forward", FWD + MAIN, "native_string_fwd.hpp")
    physical(check, "actual-owner", ABI + MAIN, "native_exception_base.hpp", "native_stdexcept_abi.hpp",
             "native_string_fwd.hpp")
    physical(check, "joint", "#include <initializer_list>\n#include <cx/algorithm_primitives.hpp>\n" +
             ABI + MAIN, "native_stdexcept_abi.hpp", "native_string_fwd.hpp", "algorithm_primitives.hpp")
    probe(check, "other-policies", POLICY + MAIN)
    probe(check, "other-owner", RENAMED + MAIN)
    for label, text in variants():
        probe(check, label, text, reject=True)
        if label in {"policy-hit", "policy-other", "full-hit", "later-body"}:
            messages = [json.loads(line).get("message", "") for line in
                        (check.work / (label + ".safety.jsonl")).read_text().splitlines()]
            expected = ("out-of-line constructor lacks" if label == "later-body" else
                        "unaccounted specialization of a declaration-only opaque template")
            require(any(expected in message for message in messages), (label, messages))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print("Strict opaque policy aliases and diagnostic interfaces PASS")


if __name__ == "__main__":
    main()
