#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove dependent fixed-extent aggregate declarations without authorizing execution."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body


BASE = """#include <cstddef>
#include <cx/native_stdexcept_abi.hpp>
namespace list {
template<class E,std::size_t L> struct slot { using type=E[L]; };
template<class E> struct slot<E,0> { using type=unsigned char; };
}
namespace items {
using Size=std::size_t;
template<class Element,Size Count> struct Box {
  using Ptr=Element*;
  using Ref=Element&;
  using Amount=Size;
  typename list::slot<Element,Count>::type storage;
  constexpr Ptr start() noexcept {if constexpr(Count)return storage;else return nullptr;}
  constexpr Ptr finish() noexcept {if constexpr(Count)return start()+Count;else return start();}
  constexpr Amount count()const noexcept {return Count;}
  [[nodiscard]] constexpr bool clear()const noexcept{return Count==0;}
  constexpr Ref operator[](Amount pos)noexcept {if(pos>=Count)__builtin_trap();return start()[pos];}
  constexpr Ref at(Amount pos){if(pos>=Count)throw std::out_of_range("bad offset");return start()[pos];}
  constexpr Ref first()noexcept {return (*this)[0];}
  constexpr Ref last()noexcept {return (*this)[Count?Count-1:0];}
  constexpr void fill(const Element& n) {if constexpr(Count)for(Amount i=0;i<Count;++i)start()[i]=n;}
};
}
"""
MAIN = "int main(){return 42;}\n"
AT = 'if(pos>=Count)throw std::out_of_range("bad offset");'
TRAP = "if(pos>=Count)__builtin_trap();"
ABI = "native_stdexcept_abi.hpp"


def positives():
    yield "base", BASE + MAIN
    yield "renamed", (BASE.replace("start", "first_address").replace("finish", "past")
                      .replace(" at(", " checked(").replace("storage", "bytes")
                      .replace("slot", "Store").replace("fill", "assign_all") + MAIN)
    yield "one-field", BASE.split("  constexpr Ptr")[0] + "};\n}\n" + MAIN
    yield "no-throwing-member", "".join(line for line in BASE.splitlines(True)
                                       if ABI not in line and AT not in line) + MAIN
    cv = """  using Cptr=const Element*;
  using Cref=const Element&;
"""
    methods = """  constexpr Cptr start()const noexcept {if constexpr(Count)return storage;else return nullptr;}
  constexpr Cref access(Amount pos)const {if(pos>=Count)throw std::out_of_range("index");return start()[pos];}
"""
    yield "cv", (BASE.replace("  using Ptr", cv + "  using Ptr")
                 .replace("  constexpr Ptr finish", methods + "  constexpr Ptr finish") + MAIN)
    yield "max-message", BASE.replace("bad offset", "m" * 256) + MAIN


def negatives():
    for name, old, replacement in (
        ("altered-storage", "slot<Element,Count>", "slot<Element,Count+1>"),
        ("extra-field", "type storage;", "type storage; int other;"),
        ("altered-alias", "using Ptr=Element*;", "using Ptr=Element**;"),
        ("null-end", "else return start();", "else return nullptr;"),
        ("end-past", "start()+Count", "start()+Count+1"),
        ("first-past", "(*this)[0]", "(*this)[Count]"),
        ("bad-back", "Count?Count-1:0", "Count?Count:0"),
        ("size-offset", "return Count;", "return Count+1;"),
        ("fill-bound", "i<Count;", "i<=Count;"),
        ("fill-step", "++i)", "--i)"),
        ("fill-rhs", "start()[i]=n;", "start()[i]=start()[0];"),
        ("trap-guard", TRAP, TRAP.replace(">=", ">")),
        ("trap-missing", TRAP, ""),
        ("missing-check", AT, ""),
        ("wrong-check", AT, AT.replace(">=", ">")),
        ("reversed-check", AT, AT.replace(">=", "<")),
        ("changed-index", AT + "return start()[pos];", AT + "return start()[0];"),
        ("conditional-else", AT, AT + "else ++pos;"),
        ("wrong-throw", AT, "if(pos>=Count)throw 1;"),
        ("extra-arg-effect", '"bad offset"', '(++pos,"bad offset")'),
        ("long-message", "bad offset", "m" * 257),
        ("missed-count", "if constexpr(Count)for", "if constexpr(false)for"),
    ):
        require(BASE.count(old) == 1, name)
        yield name, BASE.replace(old, replacement) + MAIN
    other = "namespace other { struct Problem {explicit Problem(const char*);}; }\n"
    yield "unverified-throw", other + BASE.replace("std::out_of_range", "other::Problem") + MAIN
    yield "separate-demand", BASE + 'void fail(){throw std::out_of_range("from another definition");}\n' + MAIN
    yield "formed", BASE + "int accept(items::Box<int,2>*);\n" + MAIN
    yield "explicit", BASE + "template int& items::Box<int,2>::at(items::Size);\n" + MAIN
    yield "escape", BASE + "auto address(){return &items::Box<int,2>::at;}\n" + MAIN
    call = "int main(){items::Box<int,2> b{{42,3}};return b.at(0);}\n"
    yield "call", BASE + call
    yield "out-of-range", BASE + call.replace("b.at(0)", "b.at(2)")
    yield "read", BASE + call.replace("b.at(0)", "b[0]")
    # Keep an independent refusal even as free operations in these public headers advance.
    for header in ("array", "algorithm"):
        yield "sdk-" + header, f"#include <{header}>\nint unsafe(){{throw 1;}}\n" + MAIN


def header_identity(c, facts, header):
    repo = ROOT / "sdk/runtime/include/cx" / header
    row, = [r for r in json.loads(facts.read_text())["inputs"] if Path(r["path"]).name == header]
    path = Path(row["path"]).resolve(strict=True)
    require(path.is_relative_to(c.sysroot) and hashlib.sha256(path.read_bytes()).hexdigest() ==
            row["sha256"] == hashlib.sha256(repo.read_bytes()).hexdigest(), header)
    return repo


def only_main(obj):
    elf = Elf(obj.read_bytes())
    main = elf.function("main", 1)
    allocated = [(elf.names[i], s[5]) for i, s in enumerate(elf.sec) if s[2] & 2 and s[5]]
    require([s["symbol"] for s in elf.syms if s["symbol"]] == ["main"] and
            allocated == [(".text", main["size"])] and not main["relocations"], obj)
    return main


def verify(c, name, text, accept):
    src = c.work / f"{name}.cpp"
    src.write_text(text)
    ordinary = c.compile_source(src, name + "-ordinary", course_object=True)
    obj, report, deps = [src.with_suffix(suffix) for suffix in (".obj", ".safety.jsonl", ".deps.json")]
    c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                 "-c", src, "-o", obj], expected=int(not accept))
    rows = [json.loads(r) for r in report.read_text().splitlines()]
    summary = rows[-1]
    require(summary["kind"] == "summary" and summary["accepted"] is accept, name)
    if not accept:
        issues = [r for r in rows if r.get("code") == "CXN0001"]
        require(issues and not obj.exists() and not deps.exists(), name)
        if name.startswith("sdk-"):
            path = header_identity(c, c.work / f"{name}-ordinary.deps.json", "array.hpp")
            lines = path.read_text().splitlines()
            begin = next(i for i, s in enumerate(lines, 1) if " struct array {" in s)
            end = next(i for i, s in enumerate(lines, 1) if i > begin and s == "};")
            require(not any(Path(r.get("file", "")).name == path.name and
                            begin <= r.get("line", 0) <= end for r in issues), name)
        elif name in ("formed", "explicit", "escape", "call", "out-of-range", "read"):
            require(any("specialization" in r["message"] for r in issues), name)
            if name not in ("formed", "read"):
                require(any("member demand" in r["message"] for r in issues), name)
            if name in ("call", "out-of-range"):
                require(any("call target" in r["message"] for r in issues), name)
        elif name == "separate-demand":
            require(any("member demand" in r["message"] for r in issues), name)
            require(not any(Path(r["file"]) == src and "template parameter" in r["message"] for r in issues), name)
        else:
            where = next(i for i, s in enumerate(text.splitlines(), 1) if " struct Box {" in s)
            require(any(r["line"] == where and Path(r["file"]) == src for r in issues), name)
        return
    if ABI in text:
        header_identity(c, deps, ABI)
    require(summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + s] for s in ("LowIR", "ABI", "Machine", "Object")) and
            summary["sourceFunctionsChecked"] == summary["functions"] == summary["machineFunctions"] == 1 and
            exact_body(only_main(ordinary), only_main(obj)), name)
    c.link_and_run(name + "-ordinary-run", [ordinary])
    c.link_and_run(name + "-strict-run", [obj])


def run(c):
    for name, text in positives():
        verify(c, name, text, True)
    for name, text in negatives():
        verify(c, name, text, False)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    run(c)
    print(f"Strict fixed-extent declarations, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
