#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the installed type_traits header, direct invocation probes and substitutions."""

import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require


PATTERN = """#include <cx/type_traits_core.hpp>
#include <cx/declval_core.hpp>
namespace project {using cx::rt::bool_constant;using cx::rt::false_type;using cx::rt::void_t;
namespace private_call {
template<class,class F,class... Args> struct result {};
template<class F,class... Args>
struct result<void_t<decltype(cx::rt::declval<F>()(cx::rt::declval<Args>()...))>,F,Args...> {
    using type=decltype(cx::rt::declval<F>()(cx::rt::declval<Args>()...));
};
template<class,class R,class Call> struct converts : false_type {};
template<class R,class Call>
struct converts<void_t<typename Call::type>,R,Call> : bool_constant<
    __is_void(R) || (__is_convertible(typename Call::type,R)
#if __cplusplus > 202002L
        && !__reference_converts_from_temporary(R,typename Call::type)
#endif
    )> {};
}
template<class F,class... Args>
struct ret : private_call::result<void,F,Args...> {};
template<class F,class... Args> using ret_t=typename ret<F,Args...>::type;
template<class R,class F,class... Args>
struct callable_r : private_call::converts<void,R,ret<F,Args...>> {};
template<class R,class F,class... Args>
inline constexpr bool callable_r_v=callable_r<R,F,Args...>::value;
template<class F,class... Args> struct callable : callable_r<void,F,Args...> {};
template<class F,class... Args> inline constexpr bool callable_v=callable<F,Args...>::value;
}
"""
MAIN = "int main(){return 42;}\n"
PUBLIC = "#include <type_traits>\n"
HEADERS = ("cstddef", "type_traits", "limits")


def joined(headers):
    return "".join(f"#include <{h}>\n" for h in headers) + MAIN


def refusals():
    for name, old, new in (
        ("object-state", "struct result {};", "struct result {int n;};"),
        ("not-a-pack", "declval<Args>()...))>,", "declval<F>()))>,"),
        ("wrong-call", "using type=decltype(cx::rt::declval<F>()(", "using type=decltype(cx::rt::declval<F*>()("),
        ("extra-member", "using type=decltype", "using extra=F; using type=decltype"),
        ("loses-forwarding", "declval<Args>()...));", "declval<const Args>()...));"),
        ("extra-arg", "declval<Args>()...));", "declval<Args>()...,0));"),
        ("wrong-fallback", "struct converts : false_type", "struct converts : cx::rt::true_type"),
        ("drop-temporary", "&& !__reference_converts_from_temporary(R,typename Call::type)", ""),
        ("accept-dangling", "&& !__reference", "&& __reference"),
        ("inverted-guard", "__is_void(R) ||", "__is_void(R) &&"),
        ("wrong-discard", "__is_void(R)", "__is_void(Call)"),
        ("wrong-conversion", "__is_convertible(typename Call::type,R)", "__is_convertible(R,typename Call::type)"),
        ("other-member", "void_t<typename Call::type>", "void_t<typename Call::other>"),
        ("wrong-member", "using type=decltype", "using other=decltype"),
        ("wrong-gate", "result<void,F,Args...>", "result<int,F,Args...>"),
        ("wrong-return", "converts<void,R,ret<F", "converts<void,F,ret<R"),
        ("wrong-forward", "typename ret<F,Args...>", "typename ret<F,Args*...>"),
        ("swapped", "callable_r<R,F,Args...>::value", "callable_r<F,R,Args...>::value"),
        ("dropped-args", "callable_r<void,F,Args...>", "callable_r<void,F>"),
        ("private-base", "struct ret : ", "struct ret : private "),
        ("wrong-value", "callable<F,Args...>::value", "callable<F,Args...>::other"),
    ):
        require(PATTERN.count(old) == 1, name)
        yield name, PATTERN.replace(old, new) + MAIN
    yield "declval-by-value", PATTERN.replace("#include <cx/declval_core.hpp>",
        "namespace cx::rt { template<class T> T declval() noexcept; }") + MAIN
    yield "declval-throwing", PATTERN.replace("#include <cx/declval_core.hpp>",
        "namespace cx::rt { template<class T> T&& declval(); }") + MAIN
    yield "unwired", PATTERN[:PATTERN.index("struct ret :")].rsplit("template", 1)[0] + "}\n" + MAIN
    yield "probe-use", PATTERN + "using Value=decltype(cx::rt::declval<int>());\n" + MAIN
    yield "concrete-alias", PATTERN + "using Value=project::ret_t<int(*)(int),int>;\n" + MAIN
    yield "instantiation", PATTERN + "template struct project::callable<int(*)(int),int>;\n" + MAIN
    yield "read-value", PUBLIC + "int main(){if(std::is_invocable_v<int(*)(int),int>)return 42;return 0;}\n"
    yield "read-false", PUBLIC + "int main(){if(std::is_invocable_r_v<int,int>)return 0;return 42;}\n"


def compile_probe(check, label, text, reject):
    path = check.work / (label + ".cpp")
    path.write_text(text)
    ordinary = check.compile_source(path, label + "-ordinary", course_object=True)
    obj = path.with_suffix(".obj")
    report = path.with_suffix(".safety.jsonl")
    dep = path.with_suffix(".deps.json")
    check.run(label, [*check.base, "--strict", f"--safety-report={report}", f"--dependency-facts={dep}",
                      "-c", path, "-o", obj], expected=int(reject))
    rows = [json.loads(line) for line in report.read_text().splitlines()]
    summary, = (r for r in rows if r["kind"] == "summary")
    if reject:
        issues = [r for r in rows if r.get("code") == "CXN0001" and r.get("unsupported")]
        require(issues and not summary["accepted"] and not obj.exists(), (label, rows))
        if label in {"concrete-alias", "probe-use", "instantiation", "read-value", "read-false"}:
            require(any("predicate" in r["message"] for r in issues), (label, issues))
        return
    require(summary["accepted"] and summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")) and
            all(summary[k] == 1 for k in ("sourceFunctionsChecked", "functions", "machineFunctions",
                                          "abiFunctions")) and summary["lookupIdentityChecks"] >= 12, summary)
    facts = json.loads(dep.read_text())
    require(facts["accepted"] and facts["complete"] and facts["safety"] == "strict" and
            facts["source"] == str(path) and facts["object"] == str(obj), facts)
    expected = [ROOT / "sdk/runtime/include/cx" / name for name in ("type_traits_core.hpp", "declval_core.hpp")]
    if label != "renamed":
        expected.append(ROOT / "sdk/native-minimal/freestanding-headers/include/type_traits")
    if label in {"joined", "reversed"}:
        expected.extend([ROOT / "sdk/native-minimal/include/cstddef",
                         ROOT / "sdk/native-minimal/include/stddef.h",
                         ROOT / "sdk/native-minimal/freestanding-headers/include/limits",
                         ROOT / "sdk/runtime/include/cx/native_numeric_limits.hpp"])
    for original in expected:
        item, = (row for row in facts["inputs"] if Path(row["path"]).name == original.name)
        actual = Path(item["path"]).resolve(strict=True)
        require(actual.is_relative_to(check.sysroot) and hashlib.sha256(actual.read_bytes()).hexdigest() ==
                item["sha256"] == hashlib.sha256(original.read_bytes()).hexdigest(), item)
    check.link_and_run(label + "-ordinary-run", [ordinary])
    check.link_and_run(label + "-strict-run", [obj])


def run(check):
    compile_probe(check, "public", PUBLIC + MAIN, False)
    compile_probe(check, "renamed", PATTERN + MAIN, False)
    compile_probe(check, "joined", joined(HEADERS), False)
    compile_probe(check, "reversed", joined(reversed(HEADERS)), False)
    for label, text in refusals():
        compile_probe(check, label, text, True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print("Strict public type_traits and invocation substitution controls PASS")


if __name__ == "__main__":
    main()
