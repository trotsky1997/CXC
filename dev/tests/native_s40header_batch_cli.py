#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare real Native artifacts from isolated continuations and independent actions."""
import argparse
import json
import os
from pathlib import Path
from native_s40_check import NativeCheck, require


def put(path, source):
    path.write_bytes(source.encode())
    return path


def batch(check, label, inputs, *, expected_shared, analysis=False, flags=(), verify=True):
    destination = check.work / label
    args = [*check.base, *flags]
    result = check.run(label, [*args, "--native-header-batch=" + str(destination),
                               "-fsyntax-only" if analysis else "-c", *inputs])
    require(not result.stderr, f"unexpected diagnostic from {label}")
    report = json.loads((destination / "batch.json").read_bytes())
    require(report["schema"] == "cxc.native-header-batch.v1" and not report["reusable"], report)
    require(report["actions"] == len(inputs) and report["analysis"] is analysis and
            report["independent"] + report["continuations"] == len(inputs) and
            report["continuations"] == expected_shared and
            bool(report["prefixDeclarations"]) == bool(report["checkpoints"]), report)
    for i, source in enumerate(inputs):
        prefix = destination / str(i)
        if analysis:
            outputs = [prefix.with_suffix(".analysis.json")]
            facts = json.loads(outputs[0].read_bytes())
            require(not facts["reusable"] and facts["diagnostics"]["complete"] and
                    facts["dependencies"]["source"] == str(source) and facts["dependencies"]["complete"], facts)
            solo = [*args, "--native-analysis-facts=" + str(outputs[0]), "-fsyntax-only", source]
        else:
            obj, diag, dep = outputs = [prefix.with_suffix(ext) for ext in (".o", ".diagnostics.json", ".deps.json")]
            deps = json.loads(dep.read_bytes())
            require(deps["source"] == str(source) and deps["complete"] and deps["accepted"] and
                    deps["object"] == str(obj) and deps["objectBytes"] == obj.stat().st_size and
                    deps["inputs"][0]["path"] == str(source), deps)
            require(json.loads(diag.read_bytes())["source"] == str(source), diag)
            solo = [*args, "--diagnostic-facts=" + str(diag), "--dependency-facts=" + str(dep),
                    "-c", source, "-o", obj]
        if verify:
            original = [(out, out.with_suffix(out.suffix + ".batch")) for out in outputs]
            for out, saved in original:
                out.rename(saved)
            check.run(f"{label}-solo-{i}", solo)
            for out, saved in original:
                require(saved.read_bytes() == out.read_bytes(), f"different {out} for {source}")
                saved.replace(out)
    print(label, report["checkpoints"], "checkpoints", expected_shared, "continuations", flush=True)
    return destination


def refused(check, label, sources, *flags):
    d = check.work / label
    check.run(label, [*check.base, "--native-header-batch=" + str(d), "-c", *flags, *sources], expected=1)
    require(not d.exists() or not list(d.iterdir()), f"a failed group published outputs in {d}")


def exercise(c):
    d = c.work
    src = d / "src"
    src.mkdir()
    first, last = d / "first", d / "last"
    first.mkdir()
    last.mkdir()
    flags = ["-I", first, "-I", last]
    fallback = put(last / "choice.hpp", "constexpr int choice = 36;\n")
    put(src / "item.inc", "constexpr int NAME = VALUE;\n")
    header = put(src / "shared.hpp", """#pragma once
#include <choice.hpp>
#include <cstddef>
template<int N> struct Cell { static constexpr int value = N + choice; };
#define PREFIX_VALUE __COUNTER__
constexpr int start_counter = PREFIX_VALUE;
namespace test { template<class T> constexpr int add(T x) { return x + 1; } }
""")
    os.link(header, src / "alias.hpp")
    leading = '// same physical preamble\r\n\r\n#include "shared.hpp"\r\n'
    a = put(src / "a.cpp", leading + """#include "alias.hpp"
#define VALUE 2
#define NAME A
#include "item.inc"
#undef NAME
#define NAME B
#include "item.inc"
static_assert(start_counter == 0 && PREFIX_VALUE == 1);
int callee(){return test::add(Cell<A+B>::value);}
""")
    b = put(src / "b.cpp", leading + """#ifdef VALUE
#error leaked macro
#endif
static_assert(PREFIX_VALUE==1);
int callee();
int main(){return callee()+1;}
""")
    pair = [b, a]
    batch(c, "semantic", pair, expected_shared=2, flags=flags, analysis=True)
    for label, rc in (("old", 42), ("shadow", 43), ("replace", 44), ("restored", 42)):
        earlier = first / "choice.hpp"
        if label == "shadow":
            put(earlier, "constexpr int choice = 37;\n")
        if label == "replace":
            stamp = earlier.stat()
            new = put(first / "next", "constexpr int choice = 38;\n")
            os.utime(new, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
            os.replace(new, earlier)
            require(earlier.stat().st_ino != stamp.st_ino, "in-place replacement")
        if label == "restored":
            earlier.unlink()
        out = batch(c, label, pair, expected_shared=2, flags=flags, verify=label != "restored")
        chosen = earlier if earlier.exists() else fallback
        inputs = json.loads((out / "0.deps.json").read_bytes())["inputs"]
        require(str(chosen) in {x["path"] for x in inputs}, chosen)
        c.link_and_run(label, [out / "0.o", out / "1.o"], expected=rc)

    # Both literal directives form the common prefix. One extra directive
    # appears in just one suffix and must not be skipped or shared.
    put(src / "first.hpp", "#pragma once\n#define BASE 40\n")
    put(src / "second.hpp", "struct First {}; struct Second {}; struct Third {};\n"
                            "constexpr int total = BASE + 2;\n")
    put(src / "tail.hpp", "constexpr int delta = 5;\n")
    two = '#include "first.hpp"\n// gap\n#include "second.hpp"\n'
    many = [put(src / "left.cpp", two + '#include "tail.hpp"\nint f(){return total+delta;}\n'),
            put(src / "right.cpp", two + 'int f(); int main(){return f()-5;}\n')]
    for analysis in (False, True):
        tag = "many-analysis" if analysis else "many"
        out = batch(c, tag, many, expected_shared=2, analysis=analysis)
        require(json.loads((out / "batch.json").read_text())["prefixDeclarations"] >= 3, tag)
        if not analysis:
            c.link_and_run(tag, [out / "0.o", out / "1.o"], expected=42)
    # The common last include is guarded. An unrelated later root
    # include cannot stand in for a skipped checkpoint.
    guarded = '#include "first.hpp"\n#include "first.hpp"\n'
    later = [put(src / f"guard{i}.cpp", guarded + f'// {i}\n#include "tail.hpp"\nint value = delta;\n')
             for i in range(2)]
    batch(c, "guarded", later, expected_shared=0)

    hidden = src / ".build"
    hidden.mkdir()
    put(hidden / "item.hpp", "struct Item { int value; };\n")
    private = [put(hidden / f"unit{i}.cpp", '#include "item.hpp"\nItem item;\n') for i in range(2)]
    batch(c, ".results", private, expected_shared=2)

    # Independent inputs with a source-dependent builtin, and macro-sensitive roots.
    put(src / "base.hpp", 'constexpr auto file_name = __BASE_FILE__;\n')
    depend = [put(src / name, '#include "base.hpp"\nconst char* file(){return file_name;}\n')
              for name in ("one.cpp", "two.cpp")]
    batch(c, "builtin", depend, expected_shared=0)
    condition = [put(src / f"macro{i}.cpp", f'#define VALUE {i}\n#define NAME N\n#include "item.inc"\n'
                     f'static_assert(N=={i});\n') for i in range(2)]
    batch(c, "macros", condition, expected_shared=0, analysis=True)
    # Deferred obligations cannot be finalized during the prefix.
    put(src / "late.hpp", "template<class T> int late(){return T::n;}\n"
        "struct Good { static constexpr int n = 42; };\nstruct Bad {};\n")
    both = [put(src / (ty + ".cpp"), '#include "late.hpp"\nint value(){return late<' + ty + '>();}\n')
            for ty in ("Good", "Bad")]
    refused(c, "late", both)
    refused(c, "strict", pair, *flags, "--strict")
    refused(c, "module", pair, *flags, "--module-ordinary")
    refused(c, "mix", pair, *flags, "--dependency-facts=" + str(d / "unused"))
    refused(c, "explicit", pair, *flags, "-o", d / "unused.o")
    prior = (d / "old" / "batch.json").read_bytes()
    c.run("reuse", [*c.base, *flags, f"--native-header-batch={d / 'old'}", "-c", *pair], expected=1)
    require((d / "old" / "batch.json").read_bytes() == prior, "existing batch was touched")
    print("S40HEADER_BATCH_PASS")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    exercise(NativeCheck(args.compiler, args.directory, args.runner, edition=29))
