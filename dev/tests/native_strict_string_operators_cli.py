#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise narrow-string namespace bodies and refusal on real demand."""
from pathlib import Path
import argparse
import json
import subprocess
from native_strict_new_types_cli import check, loadable


def cases(header):
    include = "#include <cx/native_char_string.hpp>\n"
    main = "int main(){return 42;}\n"
    yield "original", include + main, True
    yield "argument-names", header.replace("string& left,string& right) noexcept { left.swap(right);",
                                         "string& l,string& r) noexcept { l.swap(r);") + main, True
    begin = header.index("inline void swap(string&")
    end = header.index("} // namespace std", begin)
    before, group, after = header[:begin], header[begin:end], header[end:]
    funcs = [line for line in group.splitlines(keepends=True) if line.startswith("inline ")]
    check(len(funcs) == 19, "re-audit the namespace operations")
    changes = (
        ("left.swap(right);", "right.swap(left);"),
        ("a.compare(b)==0", "a.compare(a)==0"),
        ("a.compare(b)==0", "a.compare(b)!=0"),
        ("b.compare(a)==0", "b.compare(a)<0"),
        ("!(a==b)", "!(a==a)"),
        ("!(a==b)", "!(b==a)"),
        ("!(a==b)", "(a==b)"),
        ("a.compare(b)<0", "b.compare(a)<0"),
        ("strong_ordering::equal;", "strong_ordering::equivalent;"),
        ("a.compare(b)<0", "a.compare(b)>0"),
        ("b.compare(a)>0", "b.compare(a)<0"),
        ("b<a", "a<b"),
        ("!(b<a)", "!(a<b)"),
        ("!(a<b)", "!(b<a)"),
        ("a+=b;", "a+=a;"),
        ("a+=b;", "a+=b; a+=b;"),
        ("result(a);", "result(b);"),
        ("a+=b;", "a+='c';"),
        ("result(1,a);", "result(2,a);"),
    )
    for i, (old, new) in enumerate(changes):
        start = group.index(funcs[i])
        stop = group.index(funcs[i+1], start) if i+1 < len(funcs) else len(group)
        body = group[start:stop]
        check(body.count(old) == 1, (i, old))
        yield f"body-{i:02}", before + group[:start] + body.replace(old, new) + group[stop:] + after + main, False
    trait = "requires __is_same(basic_string<C,Tr,A>,string)"
    check(group.count(trait) == 6, "re-audit constraints")
    for i in range(6):
        rows = group.split(trait)
        altered = trait.join(rows[:i+1]) + "requires __is_same(C,C)" + trait.join(rows[i+1:])
        yield f"constraint-{i}", before + altered + after + main, False
    for name, old, new in (
        ("extra-statement", "left.swap(right);", "left.swap(right); left.swap(right);"),
        ("swap-noexcept", "right) noexcept", "right)"),
        ("swapped-traits", "requires __is_same(basic_string<C,Tr,A>", "requires __is_same(basic_string<C,A,Tr>"),
        ("template-default", "class A>", "class A=allocator<C>>"),
        ("ordinary-member", "a.compare(b)<0", "a.compare(b.c_str())<0"),
        ("reverse-copy", "string result(a);", "string result(a,1);"),
        ("same-branch", "order>0 ?", "order<0 ?"),
        ("change-local", "const int order=a.compare(b);", "const int order=b.compare(a);"),
        ("wrong-local", "string result(1,a); result+=b; return result;",
                        "string result(1,a); result+=b; return b;"),
    ):
        check(old in group, name)
        yield name, before + group.replace(old, new, 1) + after + main, False
    for name, source in (
        ("consume", "bool use(const std::string& a){return a<a;}"),
        ("extra-use", "inline bool dormant(const std::string& a){return a<a;}"),
        ("address", "using S=std::string;bool (*p)(const S&,const S&)=&std::operator<;"),
        ("swap-demand", "void use(std::string& a){std::swap(a,a);}"),
        ("add-demand", "std::string use(std::string& a){return a+'c';}"),
        ("compare-demand", "bool use(const std::string& a){return a==a;}"),
        ("ordering-demand", "auto use(const std::string& a){return a<=>a;}"),
        ("extra-copy", "inline auto extra(){return std::strong_ordering::equal;}"),
        ("dependent", "namespace std{ template<class X,class T,class A> void sink(basic_string<X,T,A>*); }"),
    ):
        yield name, include + source + "\n" + main, False


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--root", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    args = p.parse_args()
    sdk = args.root.resolve(strict=True)
    out = args.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    flags = [sdk / "bin/cxc", "--backend=native", "--target=linux", "--compile-device=cpu",
             "-std=c++29", "--sysroot=" + str(sdk / "sysroot"), "--sdk-component=freestanding-runtime",
             "-ffreestanding", "-fexceptions", "-O0"]
    header = sdk / "sysroot/usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp"
    n = 0
    for name, text, accept in cases(header.read_text().replace("#pragma once\n", "")):
        source = out / (name + ".cpp")
        source.write_text(text)
        report = out / (name + ".jsonl")
        objects = []
        for strict in (False, True):
            label = name + (".strict" if strict else ".ordinary")
            obj, deps = out / (label + ".o"), out / (label + ".deps.json")
            opts = ["--strict", "--safety-report="+str(report)] if strict else []
            cmd = [*flags, *opts, "--dependency-facts="+str(deps), "-c", source, "-o", obj]
            (out / (label+".argv.json")).write_text(json.dumps(list(map(str, cmd))))
            run = subprocess.run(cmd, cwd=out, capture_output=True, timeout=90)
            (out / (label+".stderr")).write_bytes(run.stderr)
            check(run.returncode == int(strict and not accept) and obj.exists() == deps.exists() ==
                  (not strict or accept), (label, run.stderr))
            objects.append(obj)
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary, = [r for r in rows if r.get("kind") == "summary"]
        check(summary["accepted"] == accept, name)
        if accept:
            check(not summary["errors"] and loadable(objects[0]) == loadable(objects[1]), name)
        else:
            check(summary["errors"] and any(r.get("unsupported") and r.get("code") == "CXN0001"
                                             for r in rows), name)
        n += 1
    print("narrow string operator cases", n)


if __name__ == "__main__":
    main()
