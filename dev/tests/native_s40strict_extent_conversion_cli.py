#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Probe the unmodified public fixed array, including its deferred conversions."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40strict_dispatch_tag_cli import physical_elf
from native_s40strict_extent_record_cli import MAIN, header_identity

PUBLIC = "#include <array>\n"
# Independent extra provider declarations in the same freestanding
# implementation namespace. None of these replaces the installed provider.
COPY = """template<class E,size_t L,size_t... Pos>
constexpr auto copy_elements(E(&buf)[L],index_sequence<Pos...>){
    return array<remove_cv_t<E>,L>{{buf[Pos]...}};
}
"""
MOVE = COPY.replace("copy_elements", "transfer").replace("buf[Pos]", "std::move(buf[Pos])")
CONSUMER = """template<class E,size_t L> requires(!is_array_v<E> && is_constructible_v<remove_cv_t<E>,E&>)
constexpr auto collect(E(&buf)[L]) {
    return more::copy_elements(buf,make_index_sequence<L>{});
}
"""
TAKE = CONSUMER.replace("copy_elements", "transfer").replace("E&>", "E&&>").replace("(&buf)", "(&&buf)")


def provider(helpers=COPY + MOVE, consumers=CONSUMER):
    return PUBLIC + "namespace std {namespace more {\n" + helpers + "}\n" + consumers + "}\n" + MAIN


def many(total):
    # Two occurrences are in the real installed header. Both request the
    # same dependent alias and forward to the same aggregate specialization.
    return provider("".join(COPY.replace("copy_elements", f"clone{i}") for i in range(total - 2)), "")


def positives():
    yield "public", PUBLIC + MAIN
    yield "twice", PUBLIC * 2 + MAIN
    yield "siblings", provider(COPY + MOVE, "")
    yield "collector", provider()
    yield "receiver", provider(COPY + MOVE, TAKE)
    yield "rename", provider().replace("more", "detail_helpers").replace("copy_elements", "indices").replace(
        "Pos", "Offsets").replace("buf", "elems").replace("collect", "convert")
    for count in (3, 4, 254):
        yield f"request-{count}", many(count)


def negatives():
    for name, old, new in (
        ("wrong-index", "buf[Pos]", "buf[Pos+1]"),
        ("reverse-index", "buf[Pos]", "buf[L-Pos]"),
        ("unrelated-effect", "return array", "__builtin_trap();return array"),
        ("different-length", ">,L>", ">,L+1>"),
        ("different-type", "remove_cv_t<E>", "E"),
        ("wrong-provider", "remove_cv_t<E>", "remove_reference_t<E>"),
        ("bound-plus", "buf)[L]", "buf)[L+1]"),
        ("unbounded", "buf)[L]", "buf)[]"),
        ("alternate-index", "index_sequence<Pos...>", "index_sequence<0,Pos...>"),
        ("named-pack", "index_sequence<Pos...>", "index_sequence<Pos...> pack"),
        ("extra", "{{buf[Pos]...}}", "{{buf[Pos]...,0}}"),
        ("implicit-construction", "{{buf[Pos]...}}", "{buf[Pos]...}"),
        ("lost-pack", "{{buf[Pos]...}}", "{{}}"),
        ("value-pack", "size_t... Pos", "unsigned... Pos"),
        ("qualified", "buf[Pos]", "std::forward<E>(buf[Pos])"),
        ("shadow-index", "buf[Pos]", "(buf[Pos],buf[Pos])"),
    ):
        assert old in COPY
        yield name, provider(COPY.replace(old, new), "")
    for name, old, new in (
        ("array-required", "!is_array", "is_array"),
        ("disjunction", " && ", " || "),
        ("wrong-guard", "is_array", "is_const"),
        ("swapped-trait", "is_constructible", "is_same"),
        ("construct-value", "E&>", "E>"),
        ("construct-other", "E&>", "E&&>"),
        ("different-guard", "remove_cv_t<E>", "E"),
        ("other-category", "copy_elements", "transfer"),
        ("extra-element", "<L>{}", "<L+1>{}"),
        ("other-argument", "(buf,", "(*(&buf),"),
        ("handler", "return more", "if constexpr(L)throw 1;return more"),
        ("constraint-side-effect", "!is_array_v<E>", "(__builtin_trap(),!is_array_v<E>)"),
    ):
        assert old in CONSUMER
        yield name, provider(COPY + MOVE, CONSUMER.replace(old, new))
    yield "shadowed-scope", provider(COPY, CONSUMER.replace("buf", "more"))
    yield "adjacent-overload", provider(COPY + "int copy_elements(int);\n")
    yield "variable-saturated", provider(COPY + MOVE, CONSUMER + TAKE)
    yield "alias-saturated", many(255)
    yield "alias-over", many(256)
    yield "implicit", PUBLIC + "int main(){int a[2]={42,2};return std::to_array(a)[0];}\n"
    yield "rvalue", PUBLIC + "int main(){int a[2]={42,2};return std::to_array(static_cast<int(&&)[2]>(a))[0];}\n"
    yield "address", provider(COPY, "").replace(MAIN,"auto pending=&std::more::copy_elements<int,2,0,1>;\n" + MAIN)
    yield "escaped-collector", provider().replace(MAIN,"auto pending=&std::collect<int,2>;\n" + MAIN)
    yield "converted", PUBLIC + "int main(){std::array<int,1> a{{42}};return a.at(0);}\n"
    yield "helper-demand", provider(COPY, "").replace(MAIN,
        "int main(){int a[2]={42,2};return std::more::copy_elements(a,std::index_sequence<0,1>{})[0];}\n")


def identity(c, deps):
    header_identity(c, deps, "array.hpp")
    header_identity(c, deps, "native_stdexcept_abi.hpp")
    data = json.loads(deps.read_text())
    for name in ("array", "utility", "type_traits"):
        row, = [r for r in data["inputs"] if Path(r["path"]).name == name]
        actual = Path(row["path"]).resolve(strict=True)
        expected = ROOT / "sdk/native-minimal/freestanding-headers/include" / name
        require(actual.is_relative_to(c.sysroot) and hashlib.sha256(actual.read_bytes()).hexdigest() ==
                row["sha256"] == hashlib.sha256(expected.read_bytes()).hexdigest(), name)


def verify(c, name, text, accept):
    src = c.work / f"{name}.cpp"
    src.write_text(text)
    ordinary = c.compile_source(src, name + "-ordinary", course_object=True)
    identity(c, c.work / f"{name}-ordinary.deps.json")
    obj, report, deps = [src.with_suffix(suffix) for suffix in (".obj", ".safety.jsonl", ".deps.json")]
    c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                 "-c", src, "-o", obj], expected=int(not accept))
    rows = [json.loads(r) for r in report.read_text().splitlines()]
    summary = rows[-1]
    require(summary["kind"] == "summary" and summary["accepted"] is accept, name)
    if not accept:
        issues = [r for r in rows if r.get("code") == "CXN0001" and r["unsupported"]]
        require(issues and not obj.exists() and not deps.exists() and not summary["objectBytes"], name)
        if name in ("implicit", "rvalue", "address", "escaped-collector", "converted", "helper-demand"):
            require(any("specialization" in r["message"] for r in issues), name)
            if name == "converted":
                require(any("member demand" in r["message"] for r in issues), name)
        elif name in ("alias-saturated", "alias-over", "variable-saturated"):
            reason = "variable-template" if name.startswith("variable") else "alias"
            require(any("saturated " + reason + " requests for fixed extent" in r["message"] for r in issues), name)
        else:
            require(any(Path(r["file"]) == src and r["line"] and "template" in r["message"] for r in issues), name)
        return
    identity(c, deps)
    obj_elf = Elf(obj.read_bytes())
    before = Elf(ordinary.read_bytes())
    for elf in (before, obj_elf):
        require(sorted(s["symbol"] for s in elf.syms if s["symbol"]) == ["_ZSt8in_place", "main"], name)
    require(summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + s] for s in ("LowIR", "ABI", "Machine", "Object")) and
            all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "machineFunctions",
                                           "abiFunctions", "runtimeFunctionChecks", "inlineTagsVerified")) and
            all(summary[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks", "runtimeCallChecks",
                                           "constantCallChecks", "referenceBindings")) and
            exact_body(before.function("main", 1), obj_elf.function("main", 1)) and physical_elf(obj, summary), name)
    c.link_and_run(name + "-ordinary-run", [ordinary])
    c.link_and_run(name + "-strict-run", [obj])


def run(c):
    for name, text in positives():
        verify(c, name, text, True)
    for name, text in negatives():
        verify(c, name, text, False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict fixed-array conversion, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
