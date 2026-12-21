#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check CXC's constant address rules and compare runtime assembly with a prior CXC."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


STRONG = """
int work() { return 1; }
inline int once() { return 2; }
struct Holder { int method() const { return 3; } int field; };
extern int external_func();
extern int external_data;
constexpr int datum = 42;
template<auto P> constexpr bool present = P != nullptr && nullptr != P;
static_assert(present<&work> && present<&once>);
static_assert(present<&Holder::method> && present<&Holder::field>);
static_assert(present<&external_func> && present<&external_data>);
static_assert(present<&datum> && !(nullptr == &datum));
static_assert(static_cast<const void*>(&external_data) != nullptr);
static_assert(!present<static_cast<int(*)()>(nullptr)>);
static_assert(!present<static_cast<int(Holder::*)() const>(nullptr)>);
static_assert(!present<static_cast<const int*>(nullptr)>);
consteval bool checked(int (*p)()) { return p != nullptr; }
static_assert(checked(work) && !checked(nullptr));
"""

CALLABLE = """
#include <functional>
#include <utility>
int code() { return 3; }
struct Job { int n; int get() const { return n; } };
using View = std::function_ref<int()>;
View from_code() { return View(std::cw<&code>); }
View from_job(Job& job) { return View(std::cw<&Job::get>, job); }
int main() {
  Job job{4};
  return from_code()() == 3 && from_job(job)() == 4 ? 0 : 1;
}
"""

STATIC = """
#include <meta>
#include <string>
struct Item { int n; };
consteval auto label() { return std::define_static_string(std::string("abc")); }
consteval auto object() { return std::define_static_object(Item{4}); }
static_assert(label() != nullptr && nullptr != object());
"""

RUNTIME = """
using Callback = int(*)();
int answer() { return 42; }
bool known() { return &answer != nullptr; }
bool supplied(Callback p) { return p != nullptr; }
int load(const int* p) {
  [[cx::unsafe("pointer_deref")]] { return *p; }
}
int main() {
  const int x=23;
  return known() && supplied(answer) && !supplied(nullptr) && load(&x)==23 ? 0 : 1;
}
"""

WEAK = 'extern int maybe() __attribute__((weak));\n'
EVALUATION_ERRORS = ("not a constant expression", "constant expression", "static assertion failed",
                     "non-constant condition")
NEGATIVE = [
    ("strong cannot be null", "int work();static_assert(&work == nullptr);"),
    ("actual null", "constexpr int* p=nullptr;static_assert(p != nullptr);"),
    ("runtime pointer", "int work();int(*p)()=&work;static_assert(p!=nullptr);"),
    ("unresolved reference", "extern int& ref;static_assert(&ref!=nullptr);"),
    ("weak bound through reference", "extern const int value __attribute__((weak));"
     "constexpr auto& ref=value;static_assert(&ref!=nullptr);"),
    ("integer cast", "constexpr auto p=reinterpret_cast<int*>(1);static_assert(p!=nullptr);"),
    ("invalid read", "constexpr int n=*static_cast<int*>(nullptr);static_assert(n!=0);"),
    ("ordinary weak function", WEAK + "static_assert(&maybe != nullptr);"),
    ("weak cannot be assumed missing", WEAK + "static_assert(nullptr == &maybe);"),
    ("ordinary weak data", "extern int value __attribute__((weak));static_assert(&value!=nullptr);"),
]


def invoke(program, flags, work):
    return subprocess.run([str(program), *flags], cwd=work, capture_output=True, timeout=240,
                          env=dict(os.environ, LC_ALL="C", LANG="C"), encoding="utf-8",
                          errors="replace")


def check(options, folder):
    source = folder/"case.cpp"
    rows = []

    def record(name, ok, log=""):
        rows.append({"name": name, "ok": bool(ok)})
        if not ok:
            rows[-1]["error"] = log[:1200]
            print("FAILED", name, log[:480], flush=True)

    def compile_case(name, text, flags, expect=True, errors=(), run=False):
        source.write_text(text, encoding="utf-8")
        executable = folder/("task.exe" if os.name == "nt" else "task")
        mode = ["-o", str(executable)] if run else ["-fsyntax-only"]
        result = invoke(options.cxc, [*flags, "-fdiagnostics-color=never", *mode, source.name], folder)
        msg = result.stderr
        ok = ((result.returncode == 0) == expect and result.returncode >= 0 and
              "internal compiler error" not in msg.lower() and
              (not errors or any(item in msg for item in errors)))
        if run and ok and expect:
            execution = invoke(executable, [], folder)
            ok = execution.returncode == 0
            msg += execution.stderr + f"\nexecution exited {execution.returncode}"
        record(name, ok, msg)
        return result

    strict = ["--strict", "-std=c++23"]
    for flag in ("--strict", "--verified"):
        compile_case(flag+" constant addresses", STRONG, [flag, "-std=c++23"])
    compile_case("ordinary C++", STRONG, ["-std=c++23"])
    compile_case("function and member targets", CALLABLE, ["--strict", "-std=c++26", "-O2"], run=True)
    compile_case("local target", CALLABLE + "View escape(){Job local{3};"
                 "return View(std::cw<&Job::get>, local);}", ["--strict", "-std=c++26"],
                 False, ("[CX2004]",))
    compile_case("promoted data", STATIC, ["--strict", "-std=c++26", "-freflection"])
    for name, text in NEGATIVE:
        compile_case(name, text, strict, False, EVALUATION_ERRORS)

    if os.name == "posix":
        compile_case("weak pragma", '#pragma weak w\nextern "C" int w();static_assert(&w!=nullptr);',
                     strict, False, EVALUATION_ERRORS)
        compile_case("unresolved weak alias", 'static int maybe() __attribute__((weakref("absent")));'
                     'static_assert(&maybe != nullptr);', strict, False, EVALUATION_ERRORS)
        compile_case("unresolved weak runtime", WEAK + 'int main(){return &maybe==nullptr ? 0 : 1;}',
                     [*strict, "-O2"], run=True)

    for level in ["-O0", "-O2"]:
        compile_case("ordinary execution "+level, RUNTIME, [*strict, level], run=True)
        if options.baseline:
            flags = [*strict, level, "-S", "-frandom-seed=address", source.name, "-o", "runtime.s"]
            old = invoke(options.baseline, flags, folder)
            previous = (folder/"runtime.s").read_bytes() if not old.returncode else None
            new = invoke(options.cxc, flags, folder)
            actual = (folder/"runtime.s").read_bytes() if not new.returncode else None
            record("unchanged runtime assembly "+level, previous and previous == actual,
                   old.stderr + new.stderr + "\nassembly differs or missing")

    if options.baseline:
        for name, flags in [
                ("non-CXC policy", ["-std=c++23", "-fno-delete-null-pointer-checks"]),
                ("ordinary UBSan", ["-std=c++23", "-fsanitize=undefined"]),
                ("freestanding", [*strict, "-ffreestanding"])]:
            source.write_text(STRONG, encoding="utf-8")
            args = [*flags, "-fdiagnostics-color=never", "-fsyntax-only", source.name]
            old = invoke(options.baseline, args, folder)
            new = invoke(options.cxc, args, folder)
            record(name+" unchanged", old.returncode == new.returncode and old.returncode >= 0
                   and "internal compiler error" not in (old.stderr + new.stderr).lower()
                   and old.stderr == new.stderr, old.stderr + new.stderr)
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--baseline", type=Path, help="CXC of the same SDK before the patch")
    parser.add_argument("--json", type=Path, required=True)
    opts = parser.parse_args()
    opts.cxc = opts.cxc.resolve(strict=True)
    if opts.baseline:
        opts.baseline = opts.baseline.resolve(strict=True)
    opts.json.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=opts.json.parent, prefix="address test ") as work:
        rows = check(opts, Path(work).resolve())
    count = sum(row["ok"] for row in rows)
    report = dict(schema="cxc.constexpr.address.v1", tests=rows, passed=count, total=len(rows))
    opts.json.write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")
    print(count, "/", len(rows))
    return int(count != len(rows))


if __name__ == "__main__":
    sys.exit(main())
