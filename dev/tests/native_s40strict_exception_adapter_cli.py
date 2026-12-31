#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Bind inline message adapters and reject actual exception use in Strict."""
import re
import json
from pathlib import Path

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_strict_new_types_cli import loadable
from native_self_bootstrap import checked_string_declarations

FIELDS = {"dormantAdapterFunctions": 12, "dormantAdapterEdges": 12,
          "dormantAdapterRoots": 7, "dormantAdapterAbsent": 12}
PUBLIC = "#include <stdexcept>\n"
OWNER = "#include <string>\n"
ABI = "#include <cx/native_stdexcept_abi.hpp>\n"


def evidence(summary, adapter):
    require(checked_string_declarations(summary), "owner and adapter proof")
    family = {k: v for k, v in summary.items() if k.startswith("dormantAdapter")}
    require(family == (FIELDS if adapter else {}), "adapter inventory")
    require((summary["dormantStringIncoming"], summary["dormantStringRoots"]) ==
            ((277, 26) if adapter else (273, 24)), "owner counts")
    if not adapter:
        require(not checked_string_declarations({**summary, **FIELDS}), "unexpected adapter")
        return
    require(not checked_string_declarations({**summary, "dormantAdapterExtra": 0}), "extra evidence")
    require(not checked_string_declarations({k: v for k, v in summary.items() if k not in FIELDS}),
            "missing adapter family")
    require(not checked_string_declarations({**summary, "dormantStringIncoming": 273,
                                              "dormantStringRoots": 24}), "old owner counts")
    for key in (*FIELDS, "dormantStringRoots", "dormantStringIncoming", "dormantStringAbsent"):
        require(not checked_string_declarations({k: v for k, v in summary.items() if k != key}), key)
        for value in (0, True, float(summary[key]), summary[key] - 1, summary[key] + 1):
            require(not checked_string_declarations({**summary, key: value}), key)


def negatives(header):
    for name, old, new in (
        ("pointer", "text.data()", "text.c_str()"),
        ("past-end", "text.data()", "text.data()+1"),
        ("length", "text.size()", "text.length()"),
        ("comma", "text.size()", "(text.size(),text.size())"),
        ("offset", "text.size()", "text.size()+1"),
        ("shorten", "text.data(),text.size()", "text.data()"),
        ("runtime-size", "runtime_error(text.data(),text.size())", "runtime_error(text.data(),0)"),
        ("length-conversion", "length_error(const string& text):logic_error(text)",
         "length_error(const string& text):logic_error(text.c_str())"),
        ("invalid-redirect", "invalid_argument(const string& text):logic_error(text)",
         "invalid_argument(const string& text):logic_error(\"\")"),
        ("range-redirect", "out_of_range(const string& text):logic_error(text)",
         "out_of_range(const string& text):logic_error(text.data())"),
        ("overflow-redirect", "overflow_error(const string& text):runtime_error(text)",
         "overflow_error(const string& text):runtime_error(\"overflow\")"),
        ("statement", "logic_error(text.data(),text.size()) {}",
         "logic_error(text.data(),text.size()) { (void)text.data(); }"),
        ("implicit", "explicit domain_error(const char*", "domain_error(const char*"),
        ("domain-text", "char* text) : logic_error(text)", "char* text) : logic_error(nullptr)"),
        ("domain-other", "string& text) : logic_error(text)", "string& text) : logic_error(text.c_str())"),
        ("domain-body", "string& text) : logic_error(text) {}", "string& text) : logic_error(text) { (void)text; }"),
        ("domain-parent", "public logic_error", "public runtime_error"),
        ("domain-field", "public:", "int state_; public:"),
        ("domain-final", "class domain_error", "class domain_error final"),
        ("domain-extra", "public:", "public: explicit domain_error(int) : logic_error(\"x\") {}"),
        ("domain-default", "char* text)", "char* text=\"\")"),
    ):
        require(old in header, old)
        source = header.replace(old, new, 1)
        if name == "domain-parent":
            source = source.replace(" : logic_error(text)", " : runtime_error(text)")
        yield name, source
    definitions = re.findall(r"^inline .+?$", header, re.M)
    require(len(definitions) == 6, "re-audit the ABI classes")
    for i, line in enumerate(definitions):
        yield f"absent-{i}", header.replace(line, "", 1)
    yield "absent-domain", re.sub(r"class domain_error[^}]*\}\s*explicit[^}]*\}\s*\};", "", header)
    yield "partial", ABI + 'namespace std { inline logic_error::logic_error(const string&) : logic_error("x") {} }'
    for i, cls in enumerate(("logic_error", "runtime_error", "length_error", "invalid_argument",
                             "out_of_range", "overflow_error", "domain_error")):
        yield f"demand-{i}", PUBLIC + f"inline auto demand(const std::string& x){{return std::{cls}(x);}}"
    for name, code in (
        ("call", 'void run(){std::domain_error e("live");}'),
        ("helper", 'inline auto make(const char* p){return std::domain_error(p);}'),
        ("duplicate", 'inline auto extra(const std::string& s){return s.data();}'),
        ("address", 'inline auto extra(){return &std::string::size;}'),
        ("throw", 'void run(const std::string& s){throw std::logic_error(s);}'),
        ("store", 'std::domain_error e("message");'),
    ):
        yield name, PUBLIC + code


def compile_case(check, name, source, required=(), *, negative=False):
    path = check.work / (name + ".cpp")
    path.write_text(source)
    # Source-tree cross builds select the freestanding Course ABI by .obj.
    # An installed SDK selects it for CX's usual .o extension too.
    suffix = ".o" if check.sysroot else ".obj"
    ordinary = check.work / (name + ".ordinary" + suffix)
    obj = check.work / (name + suffix)
    report = check.work / (name + ".safety.jsonl")
    deps = check.work / (name + ".deps.json")
    check.run(name + "-ordinary", [*check.base, "-c", path, "-o", ordinary], 0)
    check.run(name, [*check.base, "--strict", "--safety-report=" + str(report),
                     "--dependency-facts=" + str(deps), "-c", path, "-o", obj], int(negative))
    rows = [json.loads(line) for line in report.read_text().splitlines()]
    summary, = [row for row in rows if row["kind"] == "summary"]
    require(summary["accepted"] is not negative, name)
    if negative:
        require(not obj.exists() and not deps.exists() and summary["objectBytes"] == 0 and
                summary["errors"] > 0 and any(row.get("unsupported") and
                row.get("code") == "CXN0001" for row in rows), name)
        return
    proof = json.loads(deps.read_text())
    inputs = {Path(row["path"]).resolve(strict=True) for row in proof["inputs"]}
    require(proof["accepted"] and proof["complete"] and proof["safety"] == "strict" and
            proof["target"] == "linux-x64" and proof["source"] == str(path) and
            proof["cxxEdition"] == 29 and proof["object"] == str(obj) and {path, *required} <= inputs and
            proof["objectBytes"] == summary["objectBytes"] == obj.stat().st_size and
            not summary["errors"] and loadable(ordinary) == loadable(obj) and
            all(summary["validated" + phase] for phase in ("LowIR", "Machine", "ABI", "Object")), name)
    if check.sysroot:
        require(all(file.is_relative_to(check.sysroot) for file in inputs - {path}) and
                summary["sdkHeaderInputs"] == len(inputs) - 1, name)
    return obj, summary


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--compile-only", action="store_true", help="cross-compile and inspect ELF without running")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    check.base.append("-fexceptions")
    if check.sysroot:
        folder = check.sysroot / "usr/lib/cxc/freestanding-stdexcept/include/cx"
    else:
        check.base.append("-ffreestanding")
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        folder = check.headers / "cx"
    header = folder / "native_stdexcept.hpp"
    abi = folder / "native_stdexcept_abi.hpp"
    body = header.read_text().replace("#pragma once\n", "")
    renamed = re.sub(r"\b(domain_error|text)\b", r"other_\1", body)
    cases = (
        ("abi-before", ABI + OWNER, False), ("abi-after", OWNER + ABI, False),
        ("public", PUBLIC, True), ("string-before", OWNER + PUBLIC, True),
        ("string-after", PUBLIC + OWNER, True), ("abi-public", ABI + PUBLIC, True),
        ("overlap", PUBLIC + ABI + OWNER + PUBLIC, True),
        ("owners", "#include <memory>\n#include <exception>\n" + PUBLIC, True),
        ("renamed", renamed, True),
    )
    base, _ = compile_case(check, "base", MAIN)
    expected = Elf(base.read_bytes()).function("main", 1)
    for name, source, adapter in cases:
        required = [abi, header] if adapter and name != "renamed" else [abi]
        obj, proof = compile_case(check, name, source + MAIN, required)
        evidence(proof, adapter)
        require(proof["runtimeCallChecks"] == 0 and physical_elf(obj, proof) and
                proof["functions"] == proof["machineFunctions"] == proof["abiFunctions"] == 1 and
                exact_body(expected, Elf(obj.read_bytes()).function("main", 1)), name)
        if not args.compile_only:
            check.link_and_run(name, obj)
    count = 0
    for name, changed in negatives(body):
        require(changed != body, name)
        compile_case(check, name, changed + MAIN, negative=True)
        count += 1
    print(len(cases), "owner/adapter pairs and", count, "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
