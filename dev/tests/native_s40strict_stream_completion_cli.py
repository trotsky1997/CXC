#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Bind forward names to later typed definitions. A stream projection never certifies a stream body."""
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_strict_new_types_cli import loadable

FWD = "#include <iosfwd>\n"
UNIT = "#include <cx/native_char_traits.hpp>\n"
CLOSED = """namespace sample {
class State;
template<class U> struct Policy;
template<class E, class Rules=Policy<E>> class Stream;
using Narrow = Stream<char>;
using Wide = Stream<wchar_t>;
}
namespace sample {
class State { public: int first, second; bool status; };
template<class Value, class P> class Stream {
public:
    using Unit=Value;
    using Traits=P;
};
}
"""


def replace(text, old, new):
    require(text.count(old) == 1, old)
    return text.replace(old, new)


def negatives(projection):
    for label, old, new in (
        ("duplicate", "class State;", "class State; class State;"),
        ("late", "bool status; };", "bool status; }; class State;"),
        ("key", "class State {", "struct State {"),
        ("unverified-pointer", "int first, second", "int first, *second"),
        ("virtual", "bool status;", "bool status; virtual ~State() = default;"),
        ("private", "public: int", "private: int"),
        ("extra-head", "class Stream;", "class Stream; template<class T,class U> class Stream;"),
        ("visible-directive", "template<class Value, class P>", "inline namespace Visible {} template<class Value, class P>"),
        ("fixed-policy", "Rules=Policy<E>", "Rules=Policy<char>"),
        ("wrong-alias", "using Unit=Value;", "using Unit=P;"),
        ("cv-alias", "using Traits=P;", "using Traits=const P;"),
        ("private-alias", "public:\n    using", "private:\n    using"),
        ("extra-field", "using Unit=Value;", "using Unit=Value; Value saved;"),
        ("extra-body", "using Unit=Value;", "using Unit=Value; void run() {}"),
    ):
        yield label, replace(CLOSED, old, new)
    yield "default-at-definition", """namespace sample {
template<class T> struct Policy;
template<class A,class B> class Stream;
template<class C,class T=Policy<C>> class Stream {public:using Unit=C;using Rules=T;};
using Narrow=Stream<char>; using Wide=Stream<wchar_t>;
}
"""
    for label, tail in (
        ("extra-name", "void use(sample::Stream<char>*);"),
        ("extra-full", "void use(sample::Stream<char,sample::Policy<char>>*);"),
        ("extra-dependent", "template<class T, class U> void use(sample::Stream<T,U>*);"),
        ("layout", "static_assert(sizeof(sample::Narrow)>0);"),
        ("live", "int use(){sample::Wide value;return 0;}"),
        ("concrete-specialization", "namespace sample {template<>class Stream<char>{};}"),
        ("foreign-record", "using Other=sample::State;"),
        ("storage", "sample::Narrow *ptr=nullptr;"),
    ):
        yield label, CLOSED + tail
    for label, old, new in (
        ("qualifier", "typename Traits::int_type", "typename C::int_type"),
        ("order", "typename Traits::pos_type", "typename Traits::off_type"),
        ("extra", "typename Traits::off_type", "typename Traits::missing"),
        ("fixed", "typename Traits::int_type", "int"),
        ("pointer", "typename Traits::off_type", "typename Traits::off_type*"),
    ):
        yield label, replace(projection, old, new)


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--probe-production", action="store_true",
                        help="Also require the current real unsupported class bodies to fail at their own definitions")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    if check.sysroot:
        lib = check.sysroot / "usr/lib/cxc"
        headers = lib / "freestanding-headers/include"
        runtime = headers
        ios = lib / "freestanding-string/include/cx/native_ios.hpp"
    else:
        minimal = ROOT / "sdk/native-minimal"
        headers = minimal / "freestanding-headers/include"
        runtime = ROOT / "sdk/runtime/include"
        check.base += ["-ffreestanding", *["-I" + str(d) for d in sorted(minimal.glob("freestanding-*/include"))]]
        ios = runtime / "cx/native_ios.hpp"
    catalog = runtime / "cx/iosfwd_declarations.hpp"
    policy = runtime / "cx/native_string_fwd.hpp"
    inputs = [headers / "iosfwd", catalog, policy]
    buffers = ios.with_name("sstream.hpp").read_text()
    start = buffers.index("using char_type=C;", buffers.index("class basic_stringbuf "))
    stop = buffers.index("using allocator_type=Alloc;", start) + len("using allocator_type=Alloc;")
    buffer = (FWD + UNIT + "namespace std {template<class C,class Traits,class Alloc> "
              "class basic_stringbuf {public:\n" + buffers[start:stop] + "\n};}\n")
    # Extract the exact public projection block. The rest of basic_ios
    # (base, state, dispatch, exceptional paths) stays out of this unit.
    body = ios.read_text()
    begin = body.index("using char_type=C;", body.index("class basic_ios "))
    end = body.index("explicit basic_ios(", begin)
    projection = FWD + UNIT + "namespace std {template<class C,class Traits> class basic_ios {public:\n" + \
                 body[begin:end] + "};}\n"
    count = 0

    def observe(label, source, *, positive=False, required=(), production=False):
        nonlocal count
        if isinstance(source, str):
            path = check.work / (label + ".cpp")
            path.write_text(source + MAIN)
        else:
            path = source
        ordinary = check.work / (label + ".ordinary.o")
        deps = check.work / (label + ".ordinary.json")
        check.run(label + "-ordinary", [*check.base, "--dependency-facts=" + str(deps),
                                        "-c", path, "-o", ordinary], 0)
        observation = json.loads(deps.read_text())
        raw = {Path(i["path"]).resolve(): i["sha256"] for i in observation["inputs"]}
        require(observation["complete"] and observation["accepted"] and observation["objectBytes"] == ordinary.stat().st_size
                and all(raw.get(p.resolve()) == hashlib.sha256(p.read_bytes()).hexdigest() for p in [path, *required]), label)
        obj, proof, findings = check.compile_source(label, path, None if positive else "", required=required)
        count += 1
        if not positive:
            if production:
                catalog_sites = [item["line"] for item in findings if Path(item["file"]).name == catalog.name]
                if label == "make-dependencies":
                    # This real caller completes all three narrow classes.
                    # They cannot be charged as uninstantiated aliases.
                    narrow = [i for i, line in enumerate(catalog.read_text().splitlines(), 1)
                              if line.startswith(("using ios =", "using streambuf =", "using ostream ="))]
                    require(len(narrow) == 3 and catalog_sites == narrow, (label, catalog_sites))
                else:
                    require(not catalog_sites, (label, catalog_sites))
                    line = body[:body.index("class ios_base {")].count("\n") + 1
                    require(any(Path(item["file"]).name == ios.name and item["line"] == line
                                and item["unsupported"] for item in findings), (label, line))
            return proof
        require(physical_elf(obj, proof) and loadable(obj) == loadable(ordinary) and
                proof["functions"] == proof["machineFunctions"] == 1 and not proof["runtimeCallChecks"]
                and not proof["objectLifetimeChecks"] and not proof["unsafe"], label)
        check.link_and_run(label, obj)
        return proof

    base = observe("forward", FWD, positive=True, required=inputs)
    record = observe("same-owner", FWD + "namespace std {class ios_base { public:int a,b; };}",
                     positive=True, required=inputs)
    require(base["sdkInertOpaqueForwardChecks"] == 1 and record["sdkInertOpaqueForwardChecks"] == 0
            and record["objectLayoutChecks"] == 1 and record["lookupIdentityChecks"] == base["lookupIdentityChecks"] + 1,
            "an audited completion cannot be reported as an opaque declaration")
    observe("closed", CLOSED, positive=True)
    observe("renamed", CLOSED.replace("sample", "relocated").replace("State", "Options")
            .replace("Stream", "Channel").replace("Rules", "Choice"), positive=True)
    observe("projection", projection, positive=True, required=inputs)
    observe("before", UNIT + projection, positive=True, required=inputs)
    observe("three", buffer, positive=True, required=inputs)
    observe("allocator", replace(buffer, "allocator_type=Alloc", "allocator_type=Traits"))
    observe("allocator-demand", buffer + "void extra(std::basic_stringbuf<char>*);")
    for label, source in negatives(projection):
        observe(label, source)
    if args.probe_production:
        for label in ("ios", "ostream"):
            observe(label, f"#include <{label}>\n", required=[*inputs, ios], production=True)
        check.base += ["-I", ROOT / "dev/src"]
        observe("make-dependencies", ROOT / "dev/src/driver/make_dependencies.cpp",
                required=[*inputs, ios], production=True)
    print("stream completion ordinary/Strict pairs", count)


if __name__ == "__main__":
    main()
