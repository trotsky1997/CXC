#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe closed counter declarations. No caller or callback is authorized."""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path

from native_strict_new_types_cli import check, loadable


def main():
    parser = argparse.ArgumentParser()
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--root", type=Path, help="installed Native SDK")
    modes.add_argument("--compiler", type=Path, help="hosted CXC, use source SDK")
    parser.add_argument("--source-root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--directory", type=Path, required=True)
    opt = parser.parse_args()
    out = opt.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if opt.root:
        root = opt.root.resolve(strict=True)
        compiler = root / "bin/cxc"
        sysroot = root / "sysroot"
        flags = ["--sysroot=" + str(sysroot), "--sdk-component=freestanding-runtime"]
        lib = sysroot / "usr/lib/cxc"
        runtime = lib / "freestanding-fs-paths/include"
        memory = lib / "freestanding-memory/include"
    else:
        compiler = opt.compiler.resolve(strict=True)
        sdk = opt.source_root.resolve(strict=True) / "sdk"
        runtime = sdk / "runtime/include"
        minimal = sdk / "native-minimal"
        memory = minimal / "freestanding-memory/include"
        paths = [minimal / "include", memory, minimal / "freestanding-headers/include",
                 minimal / "freestanding-functional/include", runtime]
        flags = ["-nostdinc", "-nostdinc++", *["-I" + str(h) for h in paths]]
    header = runtime / "cx/native_shared_count.hpp"
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-O0", *flags]
    observations = {}
    include = "#include <cx/native_shared_count.hpp>\n"
    entry = "int main(){return 42;}\n"

    def observe(name, text, *, positive=False, exceptions=True, requires=(), tags=(), reason=""):
        source = out / (name + ".cpp")
        source.write_text(text)
        products = []
        report = out / (name + ".jsonl")
        deps = out / (name + ".deps.json")
        for strict in (False, True):
            product = name + (".strict" if strict else ".ordinary")
            obj = out / (product + ".o")
            argv = [*common, "-fexceptions" if exceptions else "-fno-exceptions"]
            if strict:
                argv += ["--strict", "--safety-report=" + str(report)]
                if positive:
                    argv.append("--dependency-facts=" + str(deps))
            argv += ["-c", str(source), "-o", str(obj)]
            proc = subprocess.run(argv, cwd=out, capture_output=True, timeout=90)
            (out / (product + ".stderr")).write_bytes(proc.stderr)
            observations[product] = {"argv": argv, "status": proc.returncode}
            (out / "observations.json").write_text(json.dumps(observations, indent=2) + "\n")
            accepted = positive or not strict
            check(proc.returncode == int(not accepted) and obj.exists() == accepted, (product, proc.stderr))
            products.append(obj)
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary, = [r for r in rows if r["kind"] == "summary"]
        check(summary["accepted"] is positive, name)
        if not positive:
            check(summary["errors"] and any(r.get("unsupported") and r.get("code") == "CXN0001" and
                  reason in r["message"] for r in rows), (name, rows))
            return
        check(not summary["errors"] and not summary["unsafe"] and
              all(summary[k] for k in ("validatedLowIR", "validatedABI", "validatedMachine", "validatedObject"))
              and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "machineFunctions", "abiFunctions"))
              and summary["objectBytes"] == products[1].stat().st_size, name)
        check(summary.get("inlineTagsVerified", 0) == len(tags) and
              sorted(t["name"] for t in summary.get("inlineTags", [])) == sorted(tags), name)
        keys = ("Functions", "Edges", "Links", "Atomics", "Callbacks", "NotLowered", "LimitAbsent")
        check(tuple(summary["dormantCount"+k] for k in keys) == (12, 9, 8, 4, 2, 12, 1)
              and not summary["abiCalls"], name)
        check(loadable(products[0]) == loadable(products[1]), name)
        data = json.loads(deps.read_text())
        check(data["accepted"] and data["complete"] and data["target"] == "linux-x64", name)
        files = {Path(r["path"]).resolve(): r["sha256"] for r in data["inputs"]}
        for f in (source, *requires):
            check(files.get(f.resolve()) == hashlib.sha256(f.read_bytes()).hexdigest(), (name, f))

    observe("counter", include + entry, positive=True, requires=(header,))
    observe("counter-repeated", include*2 + entry, positive=True, requires=(header,))
    observe("no-exceptions", include + entry, positive=True, requires=(header,), exceptions=False)
    extra = "#include <cx/native_unique_ptr.hpp>\n"
    for n, neighbor, tags in [
        ("unique", extra, ("_ZSt8in_place",)),
        ("mixed", extra+"#include <exception>\n#include <new>\n#include <optional>\n",
         ("_ZSt8in_place", "_ZSt7nothrow", "_ZSt7nullopt")),
    ]:
        observe(n+"-first", neighbor + include + entry, positive=True, requires=(header,), tags=tags)
        observe(n+"-last", include + neighbor + entry, positive=True, requires=(header,), tags=tags)

    original = header.read_text()
    alternate = out / "different.hpp"
    alternate.write_text(original.replace("cx::rt::native_shared_detail", "handle")
                         .replace("strong_count", "counter").replace("control", "actions")
                         .replace("maximum", "bound").replace("value_", "n_")
                         .replace("dispose", "destroy_one").replace("reclaim", "delete_one")
                         .replace("observed", "v").replace("observers", "refs")
                         .replace("try_retain", "acquire_once").replace("release_one", "decrement"))
    observe("relocated", '#include "different.hpp"\n' + entry, positive=True, requires=(alternate,))

    detail = "cx::rt::native_shared_detail::"
    t = detail + "strong_count"
    g = detail + "control"
    for name, expression in [
        ("read", "return c.count();"),
        ("retain", "return c.try_retain()?42:1;"),
        ("drop", "return c.release_one();"),
        ("inactive", "return 42;"),
    ]:
        observe("use-"+name, include+"int main(){"+t+" c;"+expression+"}\n")
    for call in ("release", "observe", "unobserve"):
        observe("control-"+call, include+"void drop("+g+"*) noexcept {}\nint main(){"+g+
                " c(&drop,&drop); c."+call+"();return 42;}\n")
    observe("bound-value", include+"int main(){return "+t+"::maximum?42:1;}\n")
    observe("type-alias", include+"using X="+t+";\n"+entry)
    observe("bound-address", include+"int main(){auto p=&"+t+"::maximum; return *p?42:1;}\n")
    observe("control-layout", include+"static_assert(sizeof("+g+")==32);\n"+entry)
    observe("read-address", include+"int main(){auto p=&"+t+"::count;return 42;}\n")
    observe("retain-address", include+"int main(){auto p=&"+t+"::try_retain;return 42;}\n")
    observe("dormant-extra", include+"inline unsigned long extra("+t+"& c){return c.release_one();}\n"+entry)

    # Each variant is still accepted and lowered in ordinary mode.
    for name, old, new in [
        ("unaligned", "alignas(8) ", ""),
        ("layout-predicate", "sizeof(strong_count)==8", "sizeof(strong_count)>=8"),
        ("scalar-predicate", "alignof(unsigned long)==8", "alignof(unsigned long)>=8"),
        ("maximum", "__LONG_MAX__", "42L"),
        ("initial-count", "initial=1", "initial=2"),
        ("initial-source", "value_(initial)", "value_(0)"),
        ("initial-bound", "initial>maximum", "initial>=maximum"),
        ("copy", "strong_count(const strong_count&)=delete;", "strong_count(const strong_count&)=default;"),
        ("assign", "operator=(const strong_count&)=delete;", "operator=(const strong_count&)=default;"),
        ("relaxed", "load_n(&value_,__ATOMIC_RELAXED)", "load_n(&value_,__ATOMIC_ACQUIRE)"),
        ("non-atomic", "return __atomic_load_n(&value_,__ATOMIC_RELAXED);", "return value_;"),
        ("first-read", "auto observed=__atomic_load_n(&value_,__ATOMIC_RELAXED);", "auto observed=value_;"),
        ("zero-retain", "observed && observed<maximum", "observed<maximum"),
        ("conditional", "observed && observed<maximum", "observed || observed<maximum"),
        ("overflow", "observed<maximum", "observed<=maximum"),
        ("desired", "observed+1", "observed+2"),
        ("address", "&value_,&observed,observed+1", "&observed,&value_,observed+1"),
        ("weak", "observed+1,false", "observed+1,true"),
        ("cas-success", "__ATOMIC_ACQUIRE,__ATOMIC_RELAXED", "__ATOMIC_RELAXED,__ATOMIC_RELAXED"),
        ("cas-failure", "__ATOMIC_ACQUIRE,__ATOMIC_RELAXED", "__ATOMIC_ACQUIRE,__ATOMIC_ACQUIRE"),
        ("success", "return true;", "return false;"),
        ("failure", "return false;", "return true;"),
        ("decrement", "1UL,__ATOMIC_ACQ_REL", "2UL,__ATOMIC_ACQ_REL"),
        ("decrement-order", "__ATOMIC_ACQ_REL", "__ATOMIC_RELEASE"),
        ("change-operation", "__atomic_fetch_sub", "__atomic_fetch_add"),
        ("wrong-result", "__atomic_fetch_sub", "__atomic_sub_fetch"),
        ("drop-underflow", "!previous || previous>maximum", "previous>maximum"),
        ("drop-overflow", "!previous || previous>maximum", "!previous"),
        ("drop-result", "return previous;", "return previous-1;"),
        ("extra-read", "return previous;", "count();return previous;"),
        ("callback-noexcept", "(*)(control*) noexcept", "(*)(control*)"),
        ("init-dup", "reclaim(free)", "reclaim(destroy)"),
        ("init-reorder", "dispose(destroy),reclaim(free)", "reclaim(free),dispose(destroy)"),
        ("init-observer", ": dispose(destroy)", ": observers(2),dispose(destroy)"),
        ("observe-wrong", "observers.try_retain()", "strong.try_retain()"),
        ("observe-success", "if(!observers", "if(observers"),
        ("wrong-target", "reclaim(this)", "dispose(this)"),
        ("null-target", "reclaim(this)", "reclaim(nullptr)"),
        ("extra-release", "reclaim(this);", "{reclaim(this);reclaim(this);}"),
        ("release-owner", "strong.release_one()", "observers.release_one()"),
        ("release-other", "observers.release_one()", "strong.release_one()"),
        ("release-count", "strong.release_one()==1", "strong.release_one()==2"),
        ("callback-reversed", "dispose(this);\n            unobserve();", "unobserve();\n            dispose(this);"),
        ("release-reclaim", "dispose(this);", "reclaim(this);"),
        ("no-observer-release", "            unobserve();", ""),
        ("more-observer-release", "            unobserve();", "            unobserve();unobserve();"),
    ]:
        check(old in original, name)
        variant = out / ("variant-"+name+".hpp")
        variant.write_text(original.replace(old, new, 1))
        observe("edit-"+name, f'#include "{variant.name}"\n' + entry)
    d = out / "partial.hpp"
    d.write_text(original[:original.index("struct control {")] + "}\n")
    observe("partial", '#include "partial.hpp"\n'+entry)
    print("closed counter declaration cases", len(observations)//2)


if __name__ == "__main__":
    main()
