#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Strict declaration-only interfaces and independent interface-demand refusal."""
import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require
from native_s40_current_posttoken_weak_exact_roles import Elf

BASE = "#include <cx/native_exception_base.hpp>\n"
MAIN = "int main(){return 42;}\n"
PRIMARY = """namespace task {
class Failure {
public:
    Failure() noexcept=default;
    virtual ~Failure() noexcept;
    virtual const char* detail() const noexcept;
};
}
"""
CHILD = """namespace task {
class Missing : public Failure {
public:
    Missing() noexcept=default;
    ~Missing() noexcept override;
    const char* detail() const noexcept override;
};
}
"""


def variants():
    for label, old, new in (
        ("body", "=default;", "{}"),
        ("throwing-default", "() noexcept=default", "() noexcept(false)=default"),
        ("deleted-default", "=default;", "=delete;"),
        ("extra-field", "public:", "int value; public:"),
        ("friend", "public:", "friend class Other; public:"),
        ("abstract", "const noexcept;", "const noexcept=0;"),
        ("returns-storage", "const char*", "char*"),
        ("different-unit", "const char*", "const unsigned char*"),
        ("not-const", "detail() const", "detail()"),
        ("throws", "detail() const noexcept", "detail() const"),
        ("expression", "detail() const noexcept", "detail() const noexcept(true)"),
        ("default-argument", "detail()", "detail(int value=0)"),
        ("observer-body", "const noexcept;", "const noexcept {return nullptr;}"),
        ("defaulted-dtor", "~Failure() noexcept;", "~Failure() noexcept=default;"),
        ("wrong-order", "virtual ~Failure() noexcept;\n    virtual const char* detail() const noexcept;",
         "virtual const char* detail() const noexcept;\n    virtual ~Failure() noexcept;"),
        ("extra-member", "public:", "public: static int f();"),
        ("weak-dtor", "virtual ~Failure()", "~Failure()"),
        ("no-access", "public:", "private:"),
        ("forced-layout", "class Failure", "class alignas(32) Failure"),
    ):
        require(PRIMARY.count(old) == 1, label)
        yield label, PRIMARY.replace(old, new) + MAIN
    for label, old, new in (
        ("virtual-base", "public Failure", "virtual public Failure"),
        ("private-base", "public Failure", "private Failure"),
        ("missing-override", "const noexcept override;", "const noexcept;"),
        ("overload", "detail() const noexcept override;", "detail(int) const noexcept;"),
        ("final", "Missing :", "Missing final :"),
        ("second-base", "public Failure", "public Failure, public Other"),
    ):
        require(CHILD.count(old) == 1, label)
        other = "namespace task {struct Other {int n;};}\n" if label == "second-base" else ""
        yield label, PRIMARY + other + CHILD.replace(old, new) + MAIN
    yield "activate", BASE + "int main(){std::bad_alloc x;return 42;}\n"
    yield "call", BASE + "int probe(const std::exception& x){return x.what()[0];}\n" + MAIN
    yield "dead-local", BASE + "int unused(){std::bad_alloc e;return 3;}\n" + MAIN
    yield "throw", BASE + "int main(){throw std::bad_alloc{};}\n"
    yield "layout", BASE + "static_assert(sizeof(std::bad_alloc)==8);\n" + MAIN
    yield "outside-definition", PRIMARY + "task::Failure::~Failure() noexcept {}\n" + MAIN
    yield "address", BASE + "int main(){auto x=&std::exception::what;return 42;}\n"


def probe(check, label, text, reject=False):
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
    issues = [r for r in rows if r.get("code") == "CXN0001" and r.get("unsupported")]
    if reject:
        require(issues and not summary["accepted"] and not obj.exists(), label)
        if label in {"activate", "call", "dead-local"}:
            require(any("member demand on declaration-only interface" in i["message"] for i in issues), label)
        return
    require(not issues and summary["accepted"] and summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")) and
            all(summary[k] == 1 for k in ("sourceFunctionsChecked", "functions", "machineFunctions",
                                          "abiFunctions", "runtimeFunctionChecks")) and
            all(summary[k] == 0 for k in ("selectedCallChecks", "constantCallChecks", "templateCallChecks",
                                           "runtimeCallChecks", "objectCallChecks")), (label, summary))
    require([s["symbol"] for s in Elf(obj.read_bytes()).syms if s["symbol"]] == ["main"], label)
    facts = json.loads(dep.read_text())
    require(facts["accepted"] and facts["complete"] and facts["safety"] == "strict" and
            facts["source"] == str(path) and facts["object"] == str(obj), facts)
    for row in facts["inputs"]:
        actual = Path(row["path"]).resolve(strict=True)
        require(actual == path or actual.is_relative_to(check.sysroot), actual)
    if BASE in text:
        original = ROOT / "sdk/runtime/include/cx/native_exception_base.hpp"
        item, = (r for r in facts["inputs"] if Path(r["path"]).name == original.name)
        require(hashlib.sha256(Path(item["path"]).read_bytes()).hexdigest() == item["sha256"] ==
                hashlib.sha256(original.read_bytes()).hexdigest(), item)
    check.link_and_run(label + "-ordinary-run", [ordinary])
    check.link_and_run(label + "-strict-run", [obj])


def run(check):
    probe(check, "physical", BASE + MAIN)
    probe(check, "unrelated", PRIMARY + CHILD + MAIN)
    probe(check, "combined", "#include <initializer_list>\n" + BASE + PRIMARY + CHILD + MAIN)
    for label, text in variants():
        probe(check, label, text, reject=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print("Strict interface declarations and demand boundaries PASS")


if __name__ == "__main__":
    main()
