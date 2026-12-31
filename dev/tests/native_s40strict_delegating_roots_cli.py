#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Keep inline delegating constructors out of native objects until actually required."""
from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN

DECLS = """extern "C" int absent();
struct N {
    int k;
    N(int x): k(x) {}
    N(): N(absent()) {}
};
inline int helper(){N n;return n.k;}
"""
IMPL = 'extern "C" int absent(){return 42;}\n'
STRING = "#include <string>\n"
REAL = """int main(){
    std::string x("abc");
    x+="d";
    return x.size()==4 && x[3]=='d' ? 42 : 1;
}
"""


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding"]

    def ordinary(key, source, flags=()):
        path = check.work / (key + ".cpp")
        obj = check.work / (key + ".o")
        path.write_text(source)
        check.run(key + "-compile", [*check.base, *flags, "-c", path, "-o", obj], 0)
        return obj, Elf(obj.read_bytes())

    _, control = ordinary("control", MAIN)
    expected = control.function("main", 1)
    for key, flags in (("dead", ()), ("optimized", ("-O2",)), ("debug", ("-g",))):
        obj, elf = ordinary(key, DECLS + MAIN, flags)
        names = {r["symbol"] for r in elf.syms}
        require("absent" not in names and not any(k.startswith("_ZN1NC") for k in names), key)
        if not flags:
            require(exact_body(expected, elf.function("main", 1)), key)
        check.link_and_run(key, obj)

    for key, prefix, live in (
        ("live", DECLS, "int main(){return helper();}"),
        ("global", DECLS, "N g;int main(){return g.k;}"),
        ("default", DECLS, "int value(N n=N()){return n.k;}int main(){return value();}"),
        ("static", DECLS, "int main(){static N n;return n.k;}"),
        ("used", DECLS.replace("N():", "__attribute__((used)) N():"), MAIN),
    ):
        obj, elf = ordinary(key, prefix + IMPL + live)
        names = {r["symbol"] for r in elf.syms if r["sectionIndex"]}
        require({"_ZN1NC1Ev", "_ZN1NC1Ei", "absent", "main"} <= names, key)
        check.link_and_run(key, obj)
    # A live call still needs the provider. Exercise a genuine cross-TU
    # relocation, then supply the definition and run the result.
    caller, elf = ordinary("caller", DECLS + "int main(){return helper();}")
    require(any(r["symbol"] == "absent" and not r["sectionIndex"] for r in elf.syms), "missing import")
    image = check.work / "cross"
    check.run("missing", [*check.base, "--linker=cxclinker", caller, "-o", image], 1)
    require(not image.exists(), "unresolved image")
    provider, _ = ordinary("provider", IMPL)
    check.run("cross-link", [*check.base, "--linker=cxclinker", caller, provider, "-o", image], 0)
    check.run("cross-run", [*check.runner, image], 42)

    if check.sysroot:
        empty, header = ordinary("string", STRING + MAIN)
        names = {r["symbol"] for r in header.syms if r["symbol"]}
        require(not names.intersection({"malloc", "free", "memmove", "memcpy", "strlen"})
                and not any("owned_char_storage" in n or "basic_string" in n for n in names)
                and exact_body(expected, header.function("main", 1)), "unused storage")
        check.link_and_run("string", empty)
        obj, _ = ordinary("append", STRING + REAL)
        check.link_and_run("append", obj)
    check.compile_source("strict-needs-proof", DECLS + IMPL + "int main(){return helper();}", "")
    print("Delegating constructors, dead, used, global, static, default, relocation, live execution PASS")


if __name__ == "__main__":
    main()
