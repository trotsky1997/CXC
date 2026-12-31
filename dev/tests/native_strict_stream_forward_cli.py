#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check primary defaults, opaque aliases and shared requests in the real stream forwards."""
import argparse
import hashlib
from itertools import combinations, permutations
import json
from pathlib import Path
import subprocess

from native_strict_new_types_cli import check, loadable
from native_s40strict_dispatch_tag_cli import physical_elf


HEADERS = {"i": "iosfwd", "v": "string_view", "x": "span", "a": "cx/native_allocator.hpp",
           "m": "memory", "e": "cx/native_stdexcept_abi.hpp", "u": "cx/native_char_traits.hpp",
           "p": "cx/native_stream_position.hpp"}
ENTRY = "int main(){return 42;}\n"


def includes(order):
    return "".join(f"#include <{HEADERS[key]}>\n" for key in order)


def orders():
    # Every subset and permutation containing iosfwd. In particular,
    # stdexcept's fully written owner alias can precede both definitions.
    for n in range(4):
        for rest in combinations("axv", n):
            for order in permutations(("i", *rest)):
                yield "".join(order)
    yield from ("ii", "iu", "ui", "ie", "ei", "ip", "pi", "im", "mi", "imvx", "xmvi", "mixv")


def edit(text, old, new):
    check(text.count(old) == 1, old)
    return text.replace(old, new)


def negatives(text):
    for label, replacement in [
        ("non-dependent", "char_traits<char>"),
        ("other-char", "char_traits<char16_t>"),
        ("cv", "char_traits<const C>"),
        ("pointer", "char_traits<C*>"),
        ("nested", "char_traits<char_traits<C>>"),
        ("wrong-family", "allocator<C>"),
        ("int", "int"),
        ("policy-cv", "const char_traits<C>"),
        ("qualified", "std::char_traits<C>"),
    ]:
        yield label, edit(text, "char_traits<C>> class basic_ios;", replacement + "> class basic_ios;")
    for label, replacement in [
        ("allocator-pointer", "allocator<C*>"),
        ("allocator-char", "allocator<char>"),
        ("allocator-traits", "allocator<Traits>"),
        ("allocator-swapped", "char_traits<C>"),
    ]:
        yield label, edit(text, "allocator<C>> class basic_stringbuf;", replacement + "> class basic_stringbuf;")
    ios = "template<class C, class Traits = char_traits<C>> class basic_ios;"
    buf = "template<class C, class Traits = char_traits<C>, class Alloc = allocator<C>> class basic_stringbuf;"
    for label, old, new in [
        ("later", ios, "template<class A,class B> class basic_ios;\n" + ios),
        ("split", buf, "template<class A,class B,class D=allocator<A>> class basic_stringbuf;\n"
                        "template<class C,class T=char_traits<C>,class A> class basic_stringbuf;"),
        ("redeclaration", ios, ios+"\ntemplate<class A,class B> class basic_ios;"),
        ("parameter", ios, ios.replace("class C,", "class C = char,")),
        ("definition", ios, ios[:-1]+" { int field; };"),
        ("requires", ios, ios.replace(">> class", ">> requires true class")),
        ("partial", ios, ios+"\ntemplate<class T> class basic_ios<int,T> {};"),
        ("specialized", ios, ios+"\ntemplate<> class basic_ios<char> {};"),
        ("other", ios, "template<class T> struct Other;\n"+ios.replace("char_traits<C>", "Other<C>")),
        ("two-allocators", buf, "template<class T>class Store;\n"+buf.replace("allocator<C>", "Store<C>")),
        ("no-wide", "using wios = basic_ios<wchar_t>;", ""),
        ("no-pair", "using ios = basic_ios<char>; using wios = basic_ios<wchar_t>;", ""),
        ("wrong-width", "wios = basic_ios<wchar_t>", "wios = basic_ios<char16_t>"),
        ("duplicate", "wios = basic_ios<wchar_t>", "wios = basic_ios<char>"),
        ("other-alias", "ios = basic_ios<char>", "ios = basic_ostream<char>"),
        ("alias-cv", "ios = basic_ios<char>", "ios = const basic_ios<char>"),
        ("arg-cv", "ios = basic_ios<char>", "ios = basic_ios<const char>"),
        ("alias-pointer", "ios = basic_ios<char>", "ios = basic_ios<char>*"),
        ("full-key", "ios = basic_ios<char>", "ios = basic_ios<char,char_traits<char>>"),
        ("partial-key", "stringbuf = basic_stringbuf<char>", "stringbuf = basic_stringbuf<char,char_traits<char>>"),
        ("typedef", "using ios = basic_ios<char>;", "typedef basic_ios<char> ios;"),
        ("inline-before", ios, "inline namespace visible {}\n"+ios),
        ("inline-between", "using ios =", "inline namespace visible {}\nusing ios ="),
    ]:
        yield label, edit(text, old, new)
    for label, ref in [
        ("additional-short", "std::basic_ios<char>"),
        ("additional-full", "std::basic_ios<char,std::char_traits<char>>"),
        ("additional-middle", "std::basic_stringbuf<char,std::char_traits<char>>"),
        ("additional-outer", "std::basic_stringbuf<char,std::char_traits<char>,std::allocator<char>>"),
        ("unexpected-type", "std::basic_ios<int>"),
        ("policy-narrow", "std::char_traits<char>"),
        ("policy-wide", "std::char_traits<wchar_t>"),
        ("allocator-narrow", "std::allocator<char>"),
        ("allocator-wide", "std::allocator<wchar_t>"),
    ]:
        yield label, includes("i") + f"void take({ref}*);\n"
    yield "saturated-policy", includes("i") + ("void take(std::char_traits<char>*);\n" * 260)
    yield "unaccounted-definition", includes("i") + "namespace std {template<>struct char_traits<char>{};}\n"
    for label, extra in [
        ("policy-hit-before", "template<class T>void take(char_traits<T>*);"),
        ("allocator-hit-before", "template<class T>void take(allocator<T>*);"),
        ("prior-unrelated", "template<class U>struct char_traits;"),
    ]:
        yield label, edit(text, "class ios_base;", extra+"\nclass ios_base;")
    for label, prefix, extra in [
        ("extra-view", "iv", "void take(std::char_traits<char>*);"),
        ("extra-view-again", "vi", "void take(std::char_traits<wchar_t>*);"),
        ("extra-exception", "xi", "void take(std::allocator<char>*);"),
        ("extra-exception-again", "ix", "void take(std::char_traits<char>*);"),
        ("extra-owner", "ia", "void take(std::allocator<wchar_t>*);"),
        ("extra-owner-again", "ai", "void take(std::allocator<char>*);"),
        ("extra-merged", "vixa", "void take(std::basic_string_view<char>*);"),
        ("third-forward", "iv", "namespace std {template<class E> struct char_traits;}"),
        ("runtime", "i", "int f(std::ios*){return 21;}"),
        ("runtime-reference", "i", "int f(const std::wstringbuf&){return 21;}"),
        ("runtime-callback", "i", "int f(void (*p)(std::istream*)){return 21;}"),
        ("storage", "i", "std::ostream* p=nullptr;"),
        ("call", "i", "int f(std::ios*); int g(){return f(nullptr);}"),
        ("allocation", "ia", "char* f(){return std::allocator<char>().allocate(1);}"),
        ("read", "iv", "bool f(){return std::char_traits<char>::eq('a','b');}"),
    ]:
        yield label, includes(prefix) + extra + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--root", type=Path, help="installed Native SDK")
    modes.add_argument("--compiler", type=Path, help="hosted CXC, use source SDK")
    parser.add_argument("--source-root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--directory", type=Path, required=True)
    opt = parser.parse_args()
    out = opt.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if opt.root:
        sdk = opt.root.resolve(strict=True)
        sysroot = sdk / "sysroot"
        compiler = sdk / "bin/cxc"
        flags = ["--sysroot="+str(sysroot), "--sdk-component=freestanding-runtime"]
        lib = sysroot / "usr/lib/cxc"
        headers = lib / "freestanding-headers/include"
        runtime = headers
        allocation = lib / "freestanding-memory/include/cx/native_allocator.hpp"
        abi = lib / "freestanding-stdexcept/include/cx/native_stdexcept_abi.hpp"
    else:
        compiler = opt.compiler.resolve(strict=True)
        sdk = opt.source_root.resolve(strict=True) / "sdk"
        minimal = sdk / "native-minimal"
        headers = minimal / "freestanding-headers/include"
        runtime = sdk / "runtime/include"
        paths = (minimal / "include", *sorted(minimal.glob("freestanding-*/include")), runtime)
        flags = ["-nostdinc", "-nostdinc++", *["-I" + str(h) for h in paths]]
        allocation = runtime / "cx/native_allocator.hpp"
        abi = runtime / "cx/native_stdexcept_abi.hpp"
    catalog = runtime / "cx/iosfwd_declarations.hpp"
    policy = runtime / "cx/native_string_fwd.hpp"
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *flags]
    observations = {}

    def observe(label, text, *, positive=False, requires=(), order="", exceptions=True, entry=ENTRY, lifetime=None):
        source = out / (label + ".cpp")
        source.write_text(text + entry)
        objects = []
        report = out / (label + ".jsonl")
        for strict in (False, True):
            name = label + (".strict" if strict else ".ordinary")
            obj = out / (name + ".o")
            deps = out / (name + ".deps.json")
            argv = [*common, "-fexceptions" if exceptions else "-fno-exceptions"]
            if strict:
                argv += ["--strict", "--safety-report=" + str(report)]
            argv += ["--dependency-facts=" + str(deps), "-c", str(source), "-o", str(obj)]
            proc = subprocess.run(argv, cwd=out, capture_output=True, timeout=90)
            (out / (name + ".stderr")).write_bytes(proc.stderr)
            check(name not in observations, name)
            observations[name] = {"argv": argv, "status": proc.returncode}
            (out / "observations.json").write_text(json.dumps(observations, indent=2) + "\n")
            ok = positive or not strict
            check(proc.returncode == int(not ok) and obj.exists() == deps.exists() == ok, (name, proc.stderr))
            if ok:
                data = json.loads(deps.read_text())
                check(data["accepted"] and data["complete"] and data["target"] == "linux-x64", name)
                inputs = {Path(d["path"]).resolve(): d["sha256"] for d in data["inputs"]}
                for f in (source, *requires):
                    check(inputs.get(f.resolve()) == hashlib.sha256(f.read_bytes()).hexdigest(), (name, f))
            objects.append(obj)
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary, = [r for r in rows if r["kind"] == "summary"]
        check(summary["accepted"] is positive, label)
        if not positive:
            check(summary["errors"] and not summary["objectBytes"] and
                  any(r.get("unsupported") and r.get("code") == "CXN0001" for r in rows), label)
            return
        check(not summary["errors"] and not summary["unsafe"] and not summary["abiCalls"] and
              all(summary[k] for k in ("validatedLowIR", "validatedABI", "validatedMachine", "validatedObject"))
              and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "machineFunctions", "abiFunctions"))
              and summary["objectBytes"] == objects[1].stat().st_size, label)
        check(loadable(objects[0]) == loadable(objects[1]), label)
        extents = [{"name": "_ZSt14dynamic_extent", "bits": (1 << 64)-1}] if "x" in order else []
        tags = ["_ZSt8in_place"] if "x" in order or "m" in order else []
        check(summary.get("inlineExtentsVerified", 0) == len(extents) and
              summary.get("inlineExtents", []) == extents and
              summary.get("inlineTagsVerified", 0) == len(tags) and
              [v["name"] for v in summary.get("inlineTags", [])] == tags, label)
        if "i" in order:
            # Three independent initial heads + 19 forwards + 38 aliases.
            check(summary["lookupIdentityChecks"] >= 60, label)
        if lifetime is not None:
            bits = [{"name": f"_ZN2cx2rt17integral_constantIbLb{i}EE5valueE", "bits": i} for i in range(2)]
            check(physical_elf(objects[-1], summary) and
                  summary["emptyStorageSlots"] == summary["emptyStorageLifetimes"] == lifetime and
                  summary["emptyStorageClears"] == 0 and summary["booleanMembers"] == bits and
                  summary["booleanMembersVerified"] == 2, label)

    real = (headers / "iosfwd", catalog, policy)
    for order in orders():
        required = list(real)
        if "x" in order:
            required.extend((headers / "span", runtime / "cx/native_span.hpp", abi))
        if "v" in order:
            required.extend((headers / "string_view", runtime / "cx/native_string_view.hpp"))
        if "a" in order or "m" in order:
            required.append(allocation)
        if "e" in order:
            required.append(abi)
        if "v" in order or "u" in order:
            required.append(runtime / "cx/native_char_traits.hpp")
        observe(order, includes(order), positive=True, requires=required, order=order)
    observe("no-eh", includes("i"), positive=True, exceptions=False, requires=real, order="i")
    observe("direct", "#include <cx/iosfwd_declarations.hpp>\n", positive=True, requires=(catalog, policy))
    observe("late-namespace", includes("i")+'#line 1 "early.hpp"\nnamespace std {inline namespace last {}}\n',
            positive=True, requires=real, order="i")
    text = catalog.read_text().replace("#pragma once", "")
    relocated = out / "renamed.hpp"
    alternate = text.replace("#include <cx/native_string_fwd.hpp>", policy.read_text())
    relocated.write_text(alternate.replace("namespace std", "namespace sample").replace("char_traits", "Units")
                         .replace("allocator", "Store").replace("basic_", "Root_")
                         .replace("Traits", "Rules").replace("Alloc", "Storage"))
    observe("relocated", '#include "renamed.hpp"\n', positive=True, requires=(relocated,))
    pair = """namespace sample {
template<class T> struct Traits;
template<class T> class Heap;
template<class C,class Policy=Traits<C>,class Store=Heap<C>> class Channel;
using Wide=Channel<wchar_t>;
using Byte=Channel<char>;
}
"""
    observe("standalone-pair", pair, positive=True)
    for name, snippet in negatives(text):
        observe(name, snippet)
    # The policy created by default substitution must also be the one
    # reconciled by the independent completed-allocator audit.
    for order in ("ia", "ai", "im", "mi"):
        for mode, entry, lifetime in (
                ("local", "int main(){std::allocator<char> a;return 42;}", 1),
                ("projection", "using C=std::allocator<char>::value_type;" + ENTRY, 0),
                ("unpaired", "static_assert(sizeof(std::allocator<char>)==1);" + ENTRY, None),
                ("extra", "void f(std::allocator<char>*);using C=std::allocator<char>::value_type;" + ENTRY, None),
                ("demand", "int main(){std::allocator<char> a;a.allocate(1);return 42;}", None)):
            observe(mode + "-" + order, includes(order), positive=lifetime is not None,
                    requires=(*real, allocation), order=order, entry=entry, lifetime=lifetime)
    print("stream-forward declaration pairs", len(observations)//2)


if __name__ == "__main__":
    main()
