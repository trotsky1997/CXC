#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Bind fpos layout to char_traits without licensing live stream operations."""
import argparse
import json
import re
import subprocess
from pathlib import Path

from native_strict_new_types_cli import check, loadable


def cases(header):
    include = "#include <cx/native_stream_position.hpp>\n"
    main = "\nint main(){return 42;}\n"
    policy = "std::char_traits<char>::pos_type"
    spec = "std::fpos<std::mbstate_t>"
    size = "static_assert(sizeof(std::streampos)==16);\n"
    identity = f"static_assert(__is_same(std::streampos,{policy}));\n"
    pair = f"static_assert(sizeof({policy})==16 && alignof({spec})==8);\n"
    for name, code in (
        ("deferred", include),
        ("identity", include + identity),
        ("size", include + size),
        ("global", include + "static_assert(sizeof(std::fpos<mbstate_t>)==16);"),
        ("direct", include + f"static_assert(__is_same({spec},{policy}));" + pair),
        # The alias declaration is the first repeated request. 255 is the
        # saturated marker, so 253 more requests remain countable.
        ("counted", include + size + f"static_assert(sizeof({spec})==16);\n" * 253),
        ("align", include + "static_assert(alignof(std::streampos)==8);"),
        ("before", "#include <iosfwd>\n#include <string_view>\n" + include + identity + pair),
        ("after", include + "#include <string_view>\n#include <iosfwd>\n" + pair + identity),
        ("span", "#include <span>\n" + include + pair + pair),
        ("traits", "#include <cx/native_char_traits.hpp>\n" + include +
         f"static_assert(__is_same({spec},std::streampos));\n" + pair),
        ("renamed", re.sub(r"\b(offset_|state_|copy|value|other|n)\b", r"local_\1", header) + size),
    ):
        yield name, code + main, True
    for name, old, new in (
        ("reorder", "streamoff offset_=0;\n    State state_{};", "State state_{};\n    streamoff offset_=0;"),
        ("mutable", "State state_{};", "mutable State state_{};"),
        ("packing", "class fpos {", "class alignas(16) fpos {"),
        ("foreign-arg", "fpos<mbstate_t>", "fpos<long>"),
        ("state-init", "state_{}", "state_{ {},1 }"),
        ("ctor", "offset_(value)", "offset_(-value)"),
        ("method", "return state_;", "return State{};"),
        ("overload", "fpos()=default;", "fpos()=default; void state(int){}"),
    ):
        check(header.count(old) == 1, (name, old))
        yield name, header.replace(old, new) + size + main, False
    for name, use in (
        ("other-tag", "static_assert(sizeof(std::fpos<long>)==16);"),
        ("other-id", "static_assert(__is_same(std::fpos<long>,std::fpos<long>));"),
        ("same-width", "struct X{long a,b;};static_assert(sizeof(X)==16);"),
        ("expression", "static_assert(sizeof(std::streampos{})==16);"),
        ("mixed", "static_assert(sizeof(std::streampos)==16 && true);"),
        ("extra-position", f"void visit({spec}*);"),
        ("extra-policy", f"void visit({policy}*);"),
        ("instantiate", "template class std::fpos<std::mbstate_t>;"),
        ("external", "extern template class std::fpos<std::mbstate_t>;"),
        ("saturated", f"static_assert(sizeof({spec})==16);\n" * 254),
        ("live", "std::streampos value{};"),
        ("ctor-call", "long tell(){std::streampos p(4);return p;}"),
        ("copy", "std::streampos copy(const std::streampos& p){return p;}"),
        ("observe", "long tell(const std::streampos& p){return p;}"),
        ("set", "void set(std::streampos& p){p.state({});}"),
        ("adjust", "void move(std::streampos& p){p+=1;}"),
        ("address", "auto get=static_cast<std::mbstate_t(std::streampos::*)()const noexcept>(&std::streampos::state);"),
        ("runtime", "int width(){return sizeof(std::streampos);}"),
        ("wide-runtime", "unsigned long width(){return sizeof(std::streampos);}"),
    ):
        # A valid measurement at another site must never cover this demand.
        yield name, include + size + use + main, False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--root", type=Path, help="installed Native SDK")
    modes.add_argument("--compiler", type=Path, help="hosted cross-compiler, use SDK sources")
    parser.add_argument("--source-root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    out = args.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if args.root:
        sdk = args.root.resolve(strict=True)
        compiler = sdk / "bin/cxc"
        search = ["--sysroot=" + str(sdk / "sysroot"), "--sdk-component=freestanding-runtime"]
        headers = sdk / "sysroot/usr/lib/cxc/freestanding-string/include"
    else:
        compiler = args.compiler.resolve(strict=True)
        sdk = args.source_root.resolve(strict=True) / "sdk"
        minimal = sdk / "native-minimal"
        headers = sdk / "runtime/include"
        search = ["-nostdinc", "-nostdinc++", "-I" + str(minimal / "include"),
                  *["-I" + str(p) for p in sorted(minimal.glob("freestanding-*/include"))], "-I" + str(headers)]
    flags = [compiler, "--backend=native", "--target=linux", "--compile-device=cpu", "-std=c++29",
             "-ffreestanding", "-fexceptions", "-O0", *search]
    header = (headers / "cx/native_stream_position.hpp").read_text().replace("#pragma once\n", "")
    results = {}
    for name, text, accept in cases(header):
        source, report = out / (name + ".cpp"), out / (name + ".jsonl")
        source.write_text(text)
        objects = []
        for strict in (False, True):
            label = name + (".strict" if strict else ".ordinary")
            obj, deps = out / (label + ".o"), out / (label + ".deps.json")
            opts = ["--strict", "--safety-report=" + str(report)] if strict else []
            cmd = [*flags, *opts, "--dependency-facts=" + str(deps), "-c", source, "-o", obj]
            (out / (label + ".argv.json")).write_text(json.dumps(list(map(str, cmd))))
            run = subprocess.run(cmd, cwd=out, capture_output=True, timeout=90)
            (out / (label + ".stderr")).write_bytes(run.stderr)
            check(run.returncode == int(strict and not accept) and
                  obj.exists() == deps.exists() == (not strict or accept), (label, run.stderr))
            objects.append(obj)
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary, = [r for r in rows if r.get("kind") == "summary"]
        check(summary["accepted"] is accept, name)
        if accept:
            proof = json.loads(deps.read_text())
            inputs = {Path(row["path"]).resolve(strict=True) for row in proof["inputs"]}
            check(proof["accepted"] and proof["complete"] and proof["safety"] == "strict" and
                  proof["source"] == str(source) and proof["object"] == str(obj) and source in inputs and
                  proof["target"] == "linux-x64" and proof["cxxEdition"] == 29 and
                  summary["objectBytes"] == proof["objectBytes"] == obj.stat().st_size, name)
            if args.root:
                check(all(p.is_relative_to(sdk / "sysroot") for p in inputs - {source}), name)
            if name != "renamed":
                check(headers / "cx/native_stream_position.hpp" in inputs, name)
            check(not summary["errors"] and not summary["runtimeCallChecks"] and
                  summary["functions"] == summary["machineFunctions"] == summary["abiFunctions"] == 1 and
                  all(summary["validated" + layer] for layer in ("LowIR", "Machine", "ABI", "Object")) and
                  loadable(objects[0]) == loadable(objects[1]), name)
            results[name] = summary
        else:
            check(summary["errors"] and summary["objectBytes"] == 0 and any(
                r.get("unsupported") and r.get("code") == "CXN0001" for r in rows), name)
            if name in ("saturated", "extra-position", "extra-policy"):
                check(any("unaccounted specialization" in r.get("message", "") for r in rows), name)
    # The two lookups in an equality do not instantiate a layout.
    base = results["deferred"]
    for case, lookups in (("identity", 2), ("size", 13), ("align", 13)):
        actual = results[case]
        check(actual["constantValueChecks"] == base["constantValueChecks"] + 1 and
              actual["lookupIdentityChecks"] == base["lookupIdentityChecks"] + lookups, case)
    print(len(results), "accepted,", len(list(out.glob("*.jsonl"))) - len(results), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
