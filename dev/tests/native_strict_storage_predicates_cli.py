#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Declaration groups copied verbatim from the SDK. No complete container claim."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_strict_new_types_cli import check, loadable


def main():
    ap = argparse.ArgumentParser()
    modes = ap.add_mutually_exclusive_group(required=True)
    modes.add_argument("--root", type=Path, help="installed Native SDK")
    modes.add_argument("--compiler", type=Path, help="hosted CXC with source SDK")
    ap.add_argument("--source-root", type=Path, default=Path(__file__).resolve().parents[2])
    ap.add_argument("--directory", required=True, type=Path)
    args = ap.parse_args()
    out = args.directory.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if args.root:
        root = args.root.resolve(strict=True)
        compiler = root / "bin/cxc"
        sysroot = root / "sysroot"
        lib = sysroot / "usr/lib/cxc"
        flags = ["--sysroot=" + str(sysroot), "--sdk-component=freestanding-runtime"]
    else:
        compiler = args.compiler.resolve(strict=True)
        sdk = args.source_root.resolve(strict=True) / "sdk"
        lib = sdk / "runtime/include"
        minimal = sdk / "native-minimal"
        flags = ["-nostdinc", "-nostdinc++", *["-I" + str(h) for h in (
            minimal / "include", minimal / "freestanding-memory/include",
            minimal / "freestanding-headers/include", minimal / "freestanding-functional/include", lib)]]
    common = [str(compiler), "--backend=native", "--compile-device=cpu", "--target=linux",
              "-std=c++29", "-ffreestanding", "-fexceptions", "-O0", *flags]
    provenance = {}
    observations = {}
    groups = {}
    for kind, detail in (("tuple", "selected_tuple_detail"), ("unique_ptr", "native_unique_detail"),
                         ("shared_ptr", "native_shared_detail"), ("vector", "finite_vector_detail"),
                         ("optional", "native_optional_detail")):
        relative = f"cx/native_{kind}.hpp"
        if args.root:
            header, = lib.glob("*/include/" + relative)
        else:
            header = lib / relative
        lines = header.read_text().splitlines(keepends=True)
        indices = [i for i, line in enumerate(lines) if "struct array_type" in line]
        check(len(indices) == 3 and indices == list(range(indices[0], indices[0]+3)), kind)
        start = indices[0]
        if kind == "optional":
            start -= 2
            check(all("struct owner_type" in line for line in lines[start:indices[0]]), kind)
        body = "".join(lines[start:indices[-1]+1])
        groups[kind] = f"namespace cx::rt::{detail} {{\n" + body + "}\n"
        provenance[kind] = {"header": str(header), "headerSha256": hashlib.sha256(header.read_bytes()).hexdigest(),
                            "fromLine": start+1, "throughLine": indices[-1]+1,
                            "declarationsSha256": hashlib.sha256(body.encode()).hexdigest()}
    (out / "declarations.json").write_text(json.dumps(provenance, indent=2) + "\n")
    intro = "#include <cstddef>\n#include <cx/utility_core.hpp>\n"
    forward = "namespace std { template<class T> class optional; }\n"
    end = "int main(){return 42;}\n"

    def observe(name, group, *, use="", positive=False, expected=""):
        src = out / (name + ".cpp")
        src.write_text(intro + group + use + end)
        report = out / (name + ".jsonl")
        objects = []
        for strict in (False, True):
            item = name + (".strict" if strict else ".ordinary")
            obj = out / (item + ".o")
            objects.append(obj)
            argv = common + (["--strict", "--safety-report="+str(report)] if strict else [])
            argv += ["-c", str(src), "-o", str(obj)]
            proc = subprocess.run(argv, cwd=out, capture_output=True, timeout=90)
            (out / (item + ".stderr")).write_bytes(proc.stderr)
            observations[item] = {"argv": argv, "status": proc.returncode}
            (out / "observations.json").write_text(json.dumps(observations, indent=2) + "\n")
            ok = positive or not strict
            check(proc.returncode == (0 if ok else 1) and obj.exists() == ok, (item, proc.stderr))
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        s, = [r for r in rows if r["kind"] == "summary"]
        check(s["accepted"] is positive, name)
        if not positive:
            check(s["errors"] and any(r.get("unsupported") and r.get("code") == "CXN0001" and
                  expected in r["message"] for r in rows), (name, [r.get("message") for r in rows]))
            return
        check(not s["errors"] and not s["unsafe"] and s["functions"] == s["sourceFunctionsChecked"] == 1 and
              s["unaryTypePrimaryChecks"] == s["unaryTypePartialChecks"] and not s["unaryTypeConcreteChecks"] and
              not s["unaryTypeValueChecks"] and all(s[k] for k in
                  ("validatedLowIR", "validatedABI", "validatedMachine", "validatedObject")), name)
        check(loadable(objects[0]) == loadable(objects[1]), name)
        return s

    baseline = observe("control", "", positive=True)
    for name, group in groups.items():
        s = observe(name, (forward if name == "optional" else "") + group, positive=True)
        check(s["lookupIdentityChecks"] == baseline["lookupIdentityChecks"]+3, name)
        check(s["unaryTypePrimaryChecks"] == baseline["unaryTypePrimaryChecks"]+int(name == "optional"), name)
    observe("together", "#include <new>\n#include <cx/inline_object_slot.hpp>\n" +
            forward + "".join(groups.values()), positive=True)
    base = forward + groups["optional"]
    observe("renamed", base.replace("std", "api").replace("api::size_t", "std::size_t")
            .replace("optional", "record").replace("array_type", "array_check").replace("owner_type", "owned"),
            positive=True)
    for name, old, new in (
        ("wrong-result", "array_type<T[]> : true_type", "array_type<T[]> : false_type"),
        ("wrong-owner", "owner_type<std::optional<T>> : true_type", "owner_type<std::optional<T>> : false_type"),
        ("different-argument", "owner_type<std::optional<T>>", "owner_type<std::optional<T*>>"),
        ("array-of-pointer", "array_type<T[N]>", "array_type<T*[N]>"),
        ("independent-bound", "T,std::size_t N> struct array_type<T[N]>", "T> struct array_type<T[3]>"),
        ("extra-member", "array_type<T[]> : true_type {}", "array_type<T[]> : true_type { int extra; }"),
        ("missing-partial", "template<class T> struct array_type<T[]> : true_type {};", ""),
        ("extra-partial", "template<class T> struct array_type<T[]>",
         "template<class T> struct array_type<T*> : true_type {};\ntemplate<class T> struct array_type<T[]>"),
    ):
        check(base.count(old) == 1, old)
        observe(name, base.replace(old, new))
    prefix = "cx::rt::native_optional_detail::"
    for name, typ in (("ordinary-argument", "array_type<int>"), ("unbounded", "array_type<int[]>"),
                      ("bounded", "array_type<int[4]>"), ("owner", "owner_type<int>")):
        observe("explicit-" + name, base, use="template struct " + prefix + typ + ";\n",
                expected="declaration-only class template")
        observe("alias-" + name, base, use="using Selected = " + prefix + typ + ";\n",
                expected="declaration-only class template")
    observe("read", base, use="static_assert(" + prefix + "array_type<int[4]>::value);\n",
            expected="declaration-only class template")
    observe("owner-use", base, use="using W = " + prefix + "owner_type<std::optional<int>>;\n",
            expected="declaration-only element transformation")
    observe("owner-explicit", base, use="template struct " + prefix + "owner_type<std::optional<int>>;\n",
            expected="declaration-only class template")
    observe("repeat", base, use="template<class T> void f(std::optional<T>*);\n",
            expected="no exact checked matching partial")
    observe("concrete", base, use="void f(std::optional<int>*);\n",
            expected="declaration-only element transformation")
    # Exact SDK declaration fragments, including the optional dependency
    # prefix. These cases do not include the later owner implementation.
    optional = Path(provenance["optional"]["header"])
    if args.root:
        expected, = lib.glob("*/include/cx/native_expected.hpp")
    else:
        expected = lib / "cx/native_expected.hpp"

    def storage(header, opening, prefix=False):
        content = header.read_text()
        check(content.count(opening) == 1, opening)
        decl = content.index(opening)
        start = content.index("#if __STDC_HOSTED__") if prefix else decl
        stop = content.index("\n};", decl)+3
        part = content[start:stop]
        provenance[opening] = {"header": str(header), "headerSha256": hashlib.sha256(header.read_bytes()).hexdigest(),
                               "fromLine": content.count("\n", 0, start)+1,
                               "throughLine": content.count("\n", 0, stop)+1,
                               "declarationsSha256": hashlib.sha256(part.encode()).hexdigest()}
        return part+"\n"

    first = storage(optional, "template<class T> union storage")
    second = storage(expected, "template<class E> union void_storage")
    prefix = storage(optional, "template<class T> union storage {", prefix=True) + "}\n"
    (out / "declarations.json").write_text(json.dumps(provenance, indent=2) + "\n")
    observe("optional-prefix", prefix, positive=True)
    observe("both-unions", first + second, positive=True)
    observe("all-storage", "#include <new>\n" + prefix + second, positive=True)
    observe("renamed-union", first.replace("storage", "Slot").replace("empty", "flag"), positive=True)
    for name, old, new in (
        ("other-tag", "unsigned char empty", "unsigned int empty"),
        ("pointer-payload", "T value", "T* value"),
        ("changed-init", "empty(0)", "value(0)"),
        ("different-value", "empty(0)", "empty(1)"),
        ("missing-init", " : empty(0)", ""),
        ("nonempty-ctor", "empty(0) {}", "empty(0) { empty=1; }"),
        ("nonempty-dtor", "~storage() noexcept {}", "~storage() noexcept { empty=1; }"),
        ("throwing-dtor", "~storage() noexcept", "~storage() noexcept(false)"),
        ("other-member", "T value;", "T value; long other;"),
    ):
        check(first.count(old) == 1, old)
        observe(name, first.replace(old, new), expected="template declaration outside")
    for name, body in (("storage", first), ("void_storage", second)):
        inst = name + "<int>"
        for form, use in (("explicit", "template union " + inst + ";"),
                          ("extern", "extern template union " + inst + ";"),
                          ("alias", "using Selected = " + inst + ";"),
                          ("materialize", "void construct(){" + inst + " local;}")):
            observe(name + "-" + form, body, use=use+"\n", expected="declaration-only class template")
    print(len(observations)//2, "ordinary/Strict storage declaration pairs PASS")


if __name__ == "__main__":
    main()
