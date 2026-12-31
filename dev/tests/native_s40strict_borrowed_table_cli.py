#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check an uncalled C table reader and prove no data or code reaches ELF."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_borrowed_table

TABLE = 'extern "C" char** rows;\n'
LOOKUP = """extern "C" inline char* lookup(const char* name) noexcept {
    if(!name||!*name||!rows)return nullptr;
    __SIZE_TYPE__ n=0;
    while(name[n]){
        if(name[n]=='=')return nullptr;
        ++n;
    }
    for(char** cursor=rows;*cursor;++cursor) {
        char* record=*cursor;
        __SIZE_TYPE__ k=0;
        while(k<n&&record[k]==name[k])++k;
        if(k==n&&record[k]=='=')return record+k+1;
    }
    return nullptr;
}
"""
PAIR = TABLE + LOOKUP
RUNTIME = """extern "C" {char** rows=nullptr;}
int main(){
    if(lookup("a") || lookup(nullptr))return 1;
    char a[]="ab=3", b[]="a=", c[]="a=other", d[]="b=1=2", e[]="bare";
    char* entries[]={a,b,c,d,e,nullptr};
    rows=entries;
    if(lookup("") || lookup("a=") || lookup("missing") || lookup("bare"))return 2;
    if(lookup("a")!=b+2 || lookup("ab")!=a+3 || lookup("b")!=d+2)return 3;
    if(*lookup("a") || lookup("b")[1]!='=')return 4;
    rows=nullptr;
    return 42;
}
"""
FIELDS = ("borrowedTableAbsent", "borrowedLookupAbsent", "borrowedTableUses")


def malformed():
    for key, old, new in (
        ("lookup-linkage", 'extern "C" inline', 'inline'),
        ("table-linkage", 'extern "C" char**', "extern char**"),
        ("interpose", "char** rows;", "char** rows __attribute__((weak));"),
        ("two-declarations", TABLE, TABLE + TABLE),
        ("wrong-guard", "!name||!*name", "!name&&!*name"),
        ("empty", "!*name||", ""),
        ("missing-table-guard", "||!rows", ""),
        ("separator", "name[n]=='='", "name[n]==':'"),
        ("order", "k<n&&record[k]==name[k]", "record[k]==name[k]&&k<n"),
        ("bounds", "k<n", "k<=n"),
        ("wrong-index", "record[k]==name[k]", "record[n]==name[k]"),
        ("test", "record[k]=='='", "record[k]!='='"),
        ("missing-length", "k==n&&", ""),
        ("start", "cursor=rows", "cursor=rows+1"),
        ("shadow", "k=0", "k=n"),
        ("advance", "++cursor", "cursor++"),
        ("side-effect", "++n;", "++n; rows=nullptr;"),
        ("offset", "record+k+1", "record+k+2"),
        ("end", "record+k+1", "record+k"),
        ("termination", "return nullptr;\n}", "return *rows;\n}"),
    ):
        require(old in PAIR, key)
        yield key, PAIR.replace(old, new) + MAIN
    yield "no-reader", TABLE + MAIN
    yield "call", PAIR + 'int main(){return lookup("a")?1:42;}'
    yield "address", PAIR + "int main(){auto p=&lookup;return 42;}"
    yield "read", PAIR + "int main(){auto p=rows;return 42;}"
    yield "extra", PAIR + "inline char** f(){return rows;}" + MAIN
    yield "default", PAIR + "void f(char** p=rows);" + MAIN
    yield "declare-and-use", PAIR + RUNTIME
    yield "sdk-active", '#include <cstdlib>\nint main(){return std::getenv("a")?1:42;}'
    yield "sdk-table", "#include <cstdlib>\nint main(){auto e=&environ;return 42;}"


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding", "-I", ROOT / "sdk/native-minimal/freestanding-cstdlib/include"]
    control, baseline, _ = check.compile_source("base", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    require(checked_borrowed_table(baseline) and all(k not in baseline for k in FIELDS), "base")
    for name, code in (("c-library", "#include <cstdlib>\n"), ("renamed", PAIR),
                       ("reader", "#include <cx/freestanding_cstdlib.hpp>\n")):
        obj, s, _ = check.compile_source(name, code + MAIN)
        elf = Elf(obj.read_bytes())
        require(checked_borrowed_table(s) and all(k in s for k in FIELDS)
                and not s["runtimeCallChecks"] and s["machineFunctions"] == s["sourceFunctionsChecked"] == 1
                and (s.get("unusedNoreturnAbsent", 0) == int(name == "c-library"))
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, s)
                and [row["symbol"] for row in elf.syms if row["symbol"]] == ["main"], name)
        for key in FIELDS:
            reduced = dict(s)
            del reduced[key]
            require(not checked_borrowed_table(reduced), "incomplete evidence")
            for value in (0, 1, 3, -1, 2.0, False, "true"):
                require(not checked_borrowed_table({**s, key: value}), "invalid " + key)
        check.link_and_run(name, obj)

    negatives = list(malformed())
    for name, source in negatives:
        path = check.work / (name + ".cpp")
        path.write_text(source)
        ordinary = path.with_suffix(".ordinary.o")
        check.run(name + "-ordinary", [*check.base, "-c", path, "-o", ordinary], 0)
        if name == "declare-and-use":
            check.link_and_run(name, ordinary)
        check.compile_source(name, path, "")
    print("Unused borrowed table, 3 absent-code proofs, ordinary lookup execution,",
          len(negatives), "paired refusals PASS")


if __name__ == "__main__":
    main()
