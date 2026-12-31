#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Bind dormant classification predicates to checked expressions and absent code."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf

HEADER = '#include "lex/token_kind.h"\n'
DECL = 'enum class Mode : unsigned char { A, B, C, D, E, F };\n'
CHOICE = """inline bool accept(Mode m) {
    return m == Mode::E || m == Mode::A || (m >= Mode::B && m <= Mode::D);
}
"""
GUARDED = """inline bool digit(const char* p, unsigned n) {
    return n != 0 && p[0] >= '0' && p[0] <= '9';
}
"""
FIELDS = ("dormantPredicates", "dormantPredicatesNotLowered", "dormantEnumUnions",
          "dormantEnumPoints", "dormantEnumRanges", "dormantGuardedReads")

# The executable consumer exercises the real public header in ordinary
# mode, including the zero-length short circuit and all byte encodings.
RUNTIME = """int main(){
    for (unsigned i=0; i<256; ++i) {
        TokenKind k=static_cast<TokenKind>(i);
        if(IsCxx20Keyword(k)!=(k==TokenKind::KW_CHAR8_T || k==TokenKind::KW_REQUIRES ||
            k==TokenKind::KW_CONCEPT || k==TokenKind::KW_CONSTEVAL || k==TokenKind::KW_CONSTINIT ||
            k==TokenKind::KW_CO_AWAIT || k==TokenKind::KW_CO_RETURN || k==TokenKind::KW_CO_YIELD)) return 1;
        bool compare=false;
        switch(k) {
        case TokenKind::OP_EQ: case TokenKind::OP_NE: case TokenKind::OP_LT: case TokenKind::OP_GT:
        case TokenKind::OP_LE: case TokenKind::OP_GE: case TokenKind::OP_SPACESHIP:
            compare=true;break;
        default: break;
        }
        if(IsComparisonOperatorToken(k)!=compare)return 2;
        char c=static_cast<char>(i);
        if(IsAlternativeSpelling(&c,1)!=(i>=97 && i<=122))return 3;
    }
    if(IsAlternativeSpelling(nullptr,0))return 4;
    return 42;
}
"""


def invalid():
    for label, old, new in (
        ("single-bound", "m >= Mode::B && ", ""),
        ("inverted", "m >= Mode::B && m <= Mode::D", "m >= Mode::D && m <= Mode::B"),
        ("crossed", "m >= Mode::B", "m >= Mode::A"),
        ("duplicated", "m == Mode::A", "m == Mode::E"),
        ("reversed", "m >= Mode::B", "Mode::B <= m"),
        ("open", "m >= Mode::B", "m > Mode::B"),
        ("test-not-equal", "m == Mode::A", "m != Mode::A"),
        ("assign-arm", "m == Mode::A", "(m=Mode::A) == Mode::A"),
        ("cast", "m >= Mode::B", "m >= static_cast<Mode>(1)"),
        ("second-variable", "m >= Mode::B", "m >= m"),
        ("reference", "Mode m", "const Mode& m"),
        ("default", "Mode m", "Mode m=Mode::A"),
        ("write", "return m", "m=Mode::A;return m"),
        ("throw-spec", "Mode m)", "Mode m) noexcept"),
    ):
        require(old in CHOICE, label)
        yield label, DECL + CHOICE.replace(old, new, 1) + MAIN
    for label, old, new in (
        ("unchecked", "n != 0 && ", ""),
        ("disjunction", "n != 0 && ", "n != 0 || "),
        ("zero", "n != 0", "n == 0"),
        ("off-by-one", "n != 0", "n != 1"),
        ("end-index", "p[0] >=", "p[n] >="),
        ("different-reads", "p[0] <=", "p[1] <="),
        ("advance", "p[0]", "p++[0]"),
        ("late-check", "n != 0 && p[0] >= '0'", "p[0] >= '0' && n != 0"),
        ("unguarded-or", "&& p[0] <=", "|| p[0] <="),
        ("range-order", "'0'", "'z'"),
        ("equal", "'0'", "'9'"),
        ("numeric", "'0'", "48"),
        ("mixed", "'9'", "p[0]"),
        ("signed-length", "unsigned n", "int n"),
        ("reference-length", "unsigned n", "const unsigned& n"),
        ("unknown-count", "n != 0", "n++ != 0"),
        ("volatile", "const char*", "const volatile char*"),
        ("mutable", "const char*", "char*"),
        ("alternative", "return n", "if (n==1)return true;return n"),
    ):
        require(old in GUARDED, label)
        yield label, GUARDED.replace(old, new, 1) + MAIN
    yield "prior-directive", "namespace {}\n" + GUARDED + MAIN
    yield "overload", "bool digit(int);\n" + GUARDED + MAIN
    yield "nested-demand", GUARDED + 'inline bool query(){return digit("5",1);}' + MAIN
    yield "pointer-address", GUARDED + 'int main(){auto p=&digit;return 42;}'
    yield "pointer-call", GUARDED + 'int main(){return digit("2",1)?42:1;}'
    yield "enum-call", DECL + CHOICE + 'int main(){return accept(Mode::C)?42:1;}'
    yield "enum-address", DECL + CHOICE + 'int main(){auto p=&accept;return 42;}'
    yield "legacy-order", DECL + 'inline bool f(Mode a){return a<Mode::E;}' + MAIN
    yield "legacy-nested", DECL + 'inline bool f(Mode a){return a<=Mode::B&&a!=Mode::C;}' + MAIN


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding"]
    root = ROOT / "dev/src"
    check.base += ["-I", root]
    headers = [root / name for name in ("lex/token_kind.h", "lex/source_language.h")]
    control, baseline, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    require(not any(baseline[k] for k in FIELDS), "control")
    for name, text, counts in (
        ("tokens", HEADER, (3, 3, 2, 8, 1, 2)),
        ("later-scope", HEADER + "#include <cstring>\nnamespace {}\n", (3, 3, 2, 8, 1, 2)),
        ("set", DECL + CHOICE, (1, 1, 1, 2, 1, 0)),
        ("first", GUARDED, (1, 1, 0, 0, 0, 2)),
        ("renamed", "namespace data {\n" + DECL + CHOICE + GUARDED + "}\n", (2, 2, 1, 2, 1, 2)),
    ):
        obj, s, _ = check.compile_source(name, text + MAIN, project_headers=headers if text.startswith(HEADER) else ())
        elf = Elf(obj.read_bytes())
        require(tuple(s[k] for k in FIELDS) == counts
                and s["functions"] == s["machineFunctions"] == s["sourceFunctionsChecked"] == 1
                and s["runtimeCallChecks"] == s["constantCallChecks"] == s["unusedInlineEnumFunctions"] == 0
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, s)
                and [r["symbol"] for r in elf.syms if r["symbol"]] == ["main"], name)
        if name == "later-scope":
            require(s["dormantSearchFunctions"] == s["dormantSearchNotLowered"] == 8, name)
        check.link_and_run(name, obj)

    def ordinary(label, source):
        src = check.work / (label + ".cpp")
        src.write_text(source)
        obj = src.with_suffix(".control.o")
        check.run(label + "-ordinary", [*check.base, "-c", src, "-o", obj], 0)
        return src, obj

    _, active = ordinary("all-values", HEADER + RUNTIME)
    check.link_and_run("all-values", active)
    negatives = list(invalid())
    for name, source in negatives:
        src, _ = ordinary(name, source)
        _, s, _ = check.compile_source(name, src, "")
        require(not any(s[k] for k in FIELDS), name + " unexpected dormant proof")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", HEADER + MAIN, "outside", prior)
    print("Strict token header, later private scope, 3 independent classifications, ordinary token exercise,",
          len(negatives), "ordinary-valid controls and group refusal")


if __name__ == "__main__":
    main()
