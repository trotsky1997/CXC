#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Run the unmodified CX core consumer. Optionally build all 20 CX project module actions."""

import argparse
import hashlib
import json
from pathlib import Path
import struct

from native_s40_check import NativeCheck, require


# These are the actual project's direct re-export edges in topological
# order. Compare the compiler observations against the declared graph.
PROVIDERS = {
    "core": (),
    "net": ("core",),
    "http": ("core", "net"),
    "model": (),
    "async": ("core",),
    "app": ("core",),
    "api": ("http", "model", "async", "app"),
    "ipc": ("core", "app"),
    "logging": ("core",),
    "logging.async": ("logging", "async"),
    "regex": ("core",),
    "logging.filter": ("logging", "regex"),
    "test": ("core",),
    "model.capnp": (),
    "model.capnp.binding": ("model", "model.capnp"),
    "model.capnp.stream": ("model.capnp",),
    "model.capnp.bound_stream": ("model.capnp.binding", "model.capnp.stream"),
    "model.capnp.rpc": ("model.capnp.binding",),
    "model.capnp.schema": ("model", "model.capnp"),
    "model.capnp.standard.rpc": ("model.capnp.rpc",),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--directory", required=True)
    parser.add_argument("--cx-root", type=Path, required=True)
    parser.add_argument("--runner")
    parser.add_argument("--all-providers", action="store_true")
    args = parser.parse_args()
    cx = args.cx_root.resolve(strict=True)
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++", "-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN",
                   f"-I{cx / 'support'}", f"-I{cx / 'examples/core-next/compat'}", f"-I{cx / 'third_party/include'}"]
    work = check.work
    records = {}
    originals = {}

    def bmi(label):
        return work / (label + ".bmi")

    def compile_unit(label, source, imports=(), *, provider=False):
        obj = work / (label + ".o")
        deps = work / (label + ".deps.json")
        diag = work / (label + ".diag.json")
        facts = work / (label + ".module.json")
        flags = []
        required = {source}
        if provider or imports:
            flags.append("--module-ordinary")
        if provider:
            flags += [f"--module-provider=cx.{label}", f"--module-bmi={bmi(label)}",
                      f"--module-facts={facts}"]
        elif imports:
            flags += [f"--module-import-facts={facts}"]
        for edge in imports:
            flags.append(f"--module-import=cx.{edge}={bmi(edge)}")
            required.add(bmi(edge))
            required.update(originals[edge])
        check.run(label, [*check.base, *flags, f"--dependency-facts={deps}", f"--diagnostic-facts={diag}",
                          "-c", source, "-o", obj])
        raw = obj.read_bytes()
        require(raw.startswith(b"\x7fELF\x02\x01") and struct.unpack_from("<HH", raw, 16) == (1, 62), label)
        d, g = json.loads(deps.read_text()), json.loads(diag.read_text())
        require(d["accepted"] and d["complete"] and d["safety"] == "ordinary-native" and
                d["target"] == "linux-x64" and d["cxxEdition"] == 29 and d["source"] == str(source) and
                d["object"] == str(obj) and d["objectBytes"] == len(raw) and
                g["accepted"] and g["complete"] and not g["diagnosticCount"], label)
        paths = set()
        for row in d["inputs"]:
            path = Path(row["path"]).resolve(strict=True)
            require(path in required or path.is_relative_to(cx / "support") or
                    path.is_relative_to(cx / "examples/core-next/compat") or
                    path.is_relative_to(cx / "third_party/include") or path.is_relative_to(check.sysroot), path)
            st = path.stat()
            require((st.st_dev, st.st_ino, st.st_size) == (row["device"], row["inode"], row["bytes"]) and
                    hashlib.sha256(path.read_bytes()).hexdigest() == row["sha256"], path)
            paths.add(path)
        require(required <= paths, (label, required - paths))
        originals[label] = {p for p in paths if p.suffix != ".bmi"}
        if provider or imports:
            r = records[label] = json.loads(facts.read_text())
            require(r["schema"] == "cxc.native-ordinary-module.v1" and r["scope"] == "native-ordinary-module-v1"
                    and r["accepted"] and r["validatedBmi"] and r["cxxEdition"] == 29 and
                    r["target"] == "linux-x64" and r["object"] == str(obj) and r["source"] == str(source)
                    and r["objectBytes"] == len(raw) and r["exportedNames"] == len(r["exports"]), label)
            expected = [{"name": f"cx.{edge}", "bmi": str(bmi(edge)), "bmiBytes": bmi(edge).stat().st_size,
                         "exportedNames": records[edge]["exportedNames"], "reexport": provider} for edge in imports]
            require(r["imports"] == expected, (label, r["imports"]))
            if provider:
                payload = bmi(label).read_bytes()
                require(r["kind"] == "provider" and r["module"] == f"cx.{label}" and
                        r["bmi"] == str(bmi(label)) and r["bmiBytes"] == len(payload) and
                        payload.startswith(b"CXOBMI01") and hashlib.sha256(payload[:-32]).digest() == payload[-32:] and
                        r["exports"] and all(e["name"] and e["type"] and e["kind"] and e["line"] > 0 and
                                             e["column"] > 0 and Path(e["file"]).resolve(strict=True) in paths
                                             for e in r["exports"]), label)
                names = {e["name"] for e in r["exports"]}
                for edge in imports:
                    require({e["name"] for e in records[edge]["exports"]} <= names, f"lost re-export from {edge}")
            else:
                require(r["kind"] == "importer" and not r["module"] and not r["exports"] and
                        not r["bmi"] and not r["bmiBytes"], label)
        print(label, len(raw), "bytes", flush=True)
        return obj

    provider = compile_unit("core", cx / "support/cx/core.cppm", provider=True)
    exports = {e["name"] for e in records["core"]["exports"]}
    require({"cx::Result", "cx::Buffer", "cx::try_shr", "cx::try_div", "cx::integer", "cx::ErrorReport"}
            <= exports, "missing core exports")
    require({cx / "support/cx/core/prelude.hpp", cx / "support/cx/core/error_report.hpp"}
            <= originals["core"], "missing global fragment inputs")
    consumer = compile_unit("current_core_consumer", cx / "tests/current_core_consumer.cpp", ["core"])
    implementation = compile_unit("error_report", cx / "support/cx/core/error_report.cpp")
    check.link_and_run("cx-core", [provider, implementation, consumer], expected=0,
                       stdout=b"cx.core consumer: 42 / committed / redacted / owned\n")
    if args.all_providers:
        for label, edges in PROVIDERS.items():
            if label != "core":
                compile_unit(label, cx / f"support/cx/{label}.cppm", edges, provider=True)


if __name__ == "__main__":
    main()
