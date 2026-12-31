#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Literal-only polymorphic declarations. No construction or calls."""
import argparse
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require
from native_s40strict_interfaces_cli import BASE, MAIN, PRIMARY, probe


def declarations(runtime):
    # These are the exact leaf declarations, not a claim for the remaining
    # unrelated owner templates or executable functions in each header.
    for stem, name in [
        ("native_optional", "bad_optional_access"),
        ("native_variant", "bad_variant_access"),
        ("native_shared_ptr", "bad_weak_ptr"),
        ("any", "bad_any_cast"),
    ]:
        original = (runtime / (stem + ".hpp")).read_text()
        marker = "class " + name + " : public exception {"
        require(original.count(marker) == 1, stem)
        start = original.index(marker)
        end = original.index("\n};", start) + 3
        yield name, original[start:end]


def samples(runtime):
    leaves = list(declarations(runtime))
    for name, declaration in leaves:
        yield name, BASE + "namespace std {\n" + declaration + "\n}\n" + MAIN, False
    group = "namespace std {\n" + "\n".join(d for _, d in leaves) + "\n}\n"
    yield "group", BASE + group + MAIN, False
    alt = """namespace task {
class Missing : public Failure {
public:
    Missing() noexcept=default;
    const char* detail() const noexcept override {return "payload" " missing";}
};
}
"""
    yield "alternate", PRIMARY + alt + MAIN, False
    for label, old, new in [
        ("pointer", '"payload" " missing"', 'nullptr'),
        ("interior", '"payload" " missing"', '"payload"+1'),
        ("nul", '"payload" " missing"', r'"a\0b"'),
        ("empty", '"payload" " missing"', '""'),
        ("extra-statement", "return", "int x=1;return"),
        ("extra-state", "public:", "int other;public:"),
        ("constructor-body", "=default;", "{}"),
        ("constructor-demand", "=default;", "{(void)detail();}"),
        ("missing-override", "noexcept override", "noexcept"),
        ("non-public", "public Failure", "private Failure"),
        ("explicit-destructor", "public:", "public: ~Missing() noexcept override=default;"),
        ("explicit-delete", "public:", "public: void operator delete(void*) noexcept;"),
        ("virtual-base", "public Failure", "public virtual Failure"),
    ]:
        require(alt.count(old) == 1, label)
        yield label, PRIMARY + alt.replace(old, new) + MAIN, True
    for label, text in [
        ("activate-leaf", "int main(){std::bad_optional_access x;return 42;}"),
        ("implicit-ctor", "int main(){std::bad_variant_access x;return 42;}"),
        ("virtual-call", "int probe(const std::bad_weak_ptr& x){return *x.what();}\n" + MAIN),
        ("direct-call", "int probe(const std::bad_any_cast& x){return *x.bad_any_cast::what();}\n" + MAIN),
        ("escape", "int main(){auto p=&std::bad_weak_ptr::what;return 42;}"),
        ("throw-leaf", "int main(){throw std::bad_optional_access{};}"),
        ("copy-leaf", "int f(const std::bad_weak_ptr& x){auto y=x;return 0;}\n" + MAIN),
        ("default-demand", "void f(std::bad_optional_access x={});\n" + MAIN),
        ("derived", "namespace std {class Again:public bad_optional_access {public:"
                    "Again() noexcept=default;const char* what() const noexcept override{return \"x\";}};}\n" + MAIN),
    ]:
        yield label, BASE + group + text + "\n", True


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    for label, source, reject in samples(ROOT / "sdk/runtime/include/cx"):
        probe(check, label, source, reject=reject)
    print("Strict literal leaf declarations and demand controls PASS")


if __name__ == "__main__":
    main()
