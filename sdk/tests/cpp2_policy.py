#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Test CX Strict against the C++ interface emitted by CX's Cpp2 translator.

No project compiler extension is used by the source. By default a tiny
interface fixture permits compiler-only validation. --include reruns the
same expressions with the real, pinned cpp2util.h. Never run rejected code.
"""
import argparse
import concurrent.futures
import json
from pathlib import Path
import subprocess
import tempfile

FIXTURE = """
#pragma once
namespace cpp2::impl {
template <class T> struct deferred_init {
  deferred_init() {}
  ~deferred_init() {}
  template<class V> void construct(V&&);
  T& value();
};
template <class T> struct out {
  out(deferred_init<T>*) {}
  out(out<T>*) {}
  out(T*) {}
  ~out() {}
  template<class V> void construct(V&&);
  T& value();
};
}
"""
PRELUDE = """
#include <cpp2util.h>
using D = cpp2::impl::deferred_init<int>;
using Out = cpp2::impl::out<int>;
"""
FILL = "void fill(Out v) { v.construct(42); }\n"
OWNER = """
struct Owner {
  Owner(int = 0) {}
  Owner(Owner&&) {}
  Owner& operator=(Owner&&) { return *this; }
  int use() const { return 1; }
};
void take(Owner item) {}
using Slot = cpp2::impl::out<Owner>;
void reset(Slot x) { x.construct(1); }
"""
TRANSFER = OWNER + "int f(){Owner x;take(static_cast<Owner&&>(x));"
CASES = {
    "sink": (TRANSFER + "return 1;}", None),
    "sink-use": (TRANSFER + "return x.use();}", 2002),
    "sink-reassign": (TRANSFER + "x=Owner();return x.use();}", None),
    "twice": (TRANSFER + "take(static_cast<Owner&&>(x));return 1;}", 2002),
    "out-restore": (TRANSFER + "reset(Slot(&x));return x.use();}", None),
    "out-other": (TRANSFER + "Owner y;reset(Slot(&y));return x.use();}", 2002),
    "out-unknown": (TRANSFER + "void ext(Slot);ext(Slot(&x));return x.use();}", 2002),
    "out-conditional": (TRANSFER + "if(x.use())reset(Slot(&x));return x.use();}", 2002),
    "out-two-owners": (OWNER + "void two(Slot a,Slot b){a.construct(1);b.construct(2);}"
                       "void f(){Owner x;two(Slot(&x),Slot(&x));}", 2001),
    "self-move": (OWNER + "int f(){Owner x;x=static_cast<Owner&&>(x);return x.use();}", 2002),
    "local": ("void f(){D d; d.construct(1); d.value()+=3;}", None),
    "read-before": ("void f(){D d; (void)d.value();}", 2007),
    "local-self": ("void f(){D d; d.construct(d.value()+1);}", 2007),
    "out-self": ("void f(Out x){x.construct(x.value()+1);}", 2007),
    "out-second": ("void f(Out x){x.construct(1); x.construct(x.value()+1);}", None),
    "double": ("void f(){D d; d.construct(1); d.construct(2);}", 2007),
    "early": ("void f(Out x,bool b){if(b)return; x.construct(1);}", 2007),
    "join": ("void f(Out x,bool b){if(b)x.construct(2);else x.construct(1); x.value()+=3;}", None),
    "gap": ("void f(Out x,bool b){if(b)x.construct(2); x.value()+=3;}", 2007),
    "loop": ("void f(Out x,int n){while(n-->0)x.construct(2);}", 2007),
    "throw": ("void f(Out x,bool b){if(b)throw 1; x.construct(1);}", None),
    "relay": (FILL+"void f(Out x){fill(Out(&x));}", None),
    "after": (FILL+"int f(){D x; fill(Out(&x));return x.value();}", None),
    "unchecked-callee": ("void external(Out); int f(){D x;external(Out(&x)); return x.value();}", 2007),
    "same-decl": ("void fill(Out);"+FILL+"void f(Out x){fill(Out(&x));}", None),
    "exception-edge": ("void may(Out x,bool b){if(b)throw 1; x.construct(1);}"
                       "int f(bool b){D x;try{may(Out(&x),b);}catch(...){return x.value();}"
                       "return x.value();}", 2007),
    "same-inout": ("void pair(int& a,int& b){a=1;b=2;}void f(int x){pair(x,x);}", 2001),
    "mutable-then-borrow": ("void pair(int&,const int&);void f(int x){pair(x,x);}", 2001),
    "same-read": ("void pair(const int&,const int&);void f(int x){pair(x,x);}", None),
    "combined-out": ("void pair(Out a,int& b){a.construct(1);b=2;}"
                     "void f(int x){pair(Out(&x),x);}", 2001),
    "combined-disjoint": ("void pair(Out a,int& b){a.construct(1);b=2;}"
                          "void f(int x,int y){pair(Out(&x),y);}", None),
    "same-out": ("void pair(Out a,Out b){a.construct(1);b.construct(2);}"
                 "void f(){D x; pair(Out(&x),Out(&x));}", 2001),
    "unnamed": ("void f(Out){}", 2007),
    "mixed-names": ("void pair(Out a,Out){a.construct(1);}"
                    "int f(){D x,y;pair(Out(&x),Out(&y));return y.value();}", 2007),
    "early-same": ("void f(Out a,bool b){if(b){a.construct(1);return;}a.construct(2);}", None),
    "alias-ok": ("int f(){D d;auto& a=d;a.construct(1);return d.value();}", None),
    "alias-write": ("void f(){D d;auto& a=d;a.construct(1);d.construct(2);}", 2007),
    "nested-condition": ("void f(Out a,bool b,bool c){if(b){if(c)a.construct(1);}else a.construct(2);}", 2007),
    "exception-only": ("void f(Out){throw 1;}", None),
    "alias-read": ("void f(){D d;auto& alias=d;(void)alias.value();}", 2007),
    "macro": ("#define READ(X) ((X).value())\nint f(){D d;return READ(d);}", 2007),
    "unsafe": ("int f(){D d;[[cx::unsafe]] { return d.value(); }}", 2007),
    "other": ("namespace other::impl {template<class T>struct out{T value();}; "
              "int f(out<int> x){return x.value();}}", None),
    "ordinary": ("struct Item{int value(); void construct(int);};"
                 "void f(Item x){x.construct(x.value()+1);}", None),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--include", type=Path)
    parser.add_argument("--json", type=Path)
    parser.add_argument("--std", choices=(23, 26, 29), type=int, default=29)
    parser.add_argument("-j", "--jobs", type=int, default=3)
    args = parser.parse_args()
    compiler = args.cxc.resolve(strict=True)
    args.work.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=args.work, prefix="cpp2-contract-") as d:
        folder = Path(d).resolve()
        search = ["-isystem", str(folder)]
        header = FIXTURE
        if args.include:
            include = args.include.resolve(strict=True)
            search += ["-isystem", str(include)]
            header = (include / "cpp2util.h").read_text(encoding="utf-8")
        (folder / "cpp2util.h").write_text(header, encoding="utf-8")
        def test(item):
            name, (source, rejected) = item
            path = folder / (name + ".cpp")
            path.write_text(PRELUDE + source + "\n", encoding="utf-8")
            p = subprocess.run([compiler, f"-std=c++{args.std}", "-fsyntax-only",
                                "--strict", *search, path], cwd=folder, timeout=180,
                               capture_output=True, text=True, errors="replace")
            ok = p.returncode == 0 if not rejected else (
                p.returncode > 0 and f"[CX{rejected}]" in p.stderr and "internal compiler error" not in p.stderr)
            if not ok:
                print(name, p.returncode, p.stderr[:480], flush=True)
            return dict(name=name, passed=ok, diagnostic=rejected)

        with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
            rows = list(pool.map(test, CASES.items()))
        passed = sum(r["passed"] for r in rows)
        print(f"Cpp2 C++{args.std} payload checks {passed}/{len(rows)}")
        if args.json:
            args.json.write_text(json.dumps({"schema":"cxc.cpp2.policy.v1","passed":passed,
                                           "profile":"library" if args.include else "fixture",
                                           "cases":rows}, indent=2)+"\n", encoding="utf-8")
        return int(passed != len(rows))


if __name__ == "__main__":
    raise SystemExit(main())
