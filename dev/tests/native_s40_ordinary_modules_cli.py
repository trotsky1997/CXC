#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile and execute a source-backed Native module graph, including failed transactions."""

import argparse
import hashlib
import json

from native_s40_check import NativeCheck, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--directory", required=True)
    parser.add_argument("--runner")
    parser.add_argument("--check-scan", action="store_true", help="also check ordinary P1689 import order")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    work = check.work
    interface = {}
    artifacts = {}
    inputs = {}

    def put(name, contents):
        path = work / name
        path.write_text(contents)
        return path

    def build(name, contents, imports=(), headers=(), *, consumer=False):
        source = put(name + (".cpp" if consumer else ".cppm"), contents)
        if args.check_scan:
            output = name + ".o"
            rule = {"primary-output": output,
                    "x-cxc-imports": [{"logical-name": k, "reexport": flag} for k, flag in imports]}
            if not consumer:
                rule["provides"] = [{"logical-name": name, "is-interface": True}]
            if imports:
                rule["requires"] = [{"logical-name": k} for k in sorted(k for k, _ in imports)]
            for fmt in ("cxc-p1689r5", "p1689r5"):
                label = name + "-" + fmt
                ddi = work / (label + ".ddi")
                check.run(label, [*check.base, "-E", "-fmodules-ts", f"-fdeps-format={fmt}",
                                  f"-fdeps-file={ddi}", f"-fdeps-target={output}", "-x", "c++",
                                  source, "-o", work / (label + ".ii")])
                expected = rule.copy()
                if fmt == "p1689r5":
                    del expected["x-cxc-imports"]
                require(json.loads(ddi.read_text()) == {"version": 1, "revision": 0, "rules": [expected]},
                        f"wrong module scan {label}")
        facts = work / (name + ".module.json")
        bmi = work / (name + ".bmi")
        flags = ["--module-ordinary"]
        deps = set(headers)
        entries = []
        for edge, exported in imports:
            path = work / (edge + ".bmi")
            flags.append(f"--module-import={edge}={path}")
            deps.update(inputs[edge])
            deps.add(path)
            entries.append({"name": edge, "bmi": str(path), "bmiBytes": path.stat().st_size,
                            "reexport": exported, "exportedNames": len(interface[edge])})
        if consumer:
            flags += [f"--module-import-facts={facts}"]
        else:
            flags += [f"--module-provider={name}", f"--module-bmi={bmi}", f"--module-facts={facts}"]
        obj = check.compile_source(source, flags=flags, external_inputs=deps)
        receipt = json.loads(facts.read_text())
        exports = receipt["exports"]
        require(receipt == {"schema": "cxc.native-ordinary-module.v1", "scope": "native-ordinary-module-v1",
                            "kind": "importer" if consumer else "provider", "accepted": True, "validatedBmi": True,
                            "target": "linux-x64", "cxxEdition": 29, "source": str(source), "object": str(obj),
                            "objectBytes": obj.stat().st_size, "module": "" if consumer else name,
                            "bmi": "" if consumer else str(bmi), "bmiBytes": 0 if consumer else bmi.stat().st_size,
                            "exports": exports, "exportedNames": len(exports), "imports": entries}, receipt)
        if consumer:
            require(not exports and not bmi.exists(), "an importer published an interface")
        else:
            data = bmi.read_bytes()
            require(data.startswith(b"CXOBMI01") and hashlib.sha256(data[:-32]).digest() == data[-32:],
                    "invalid ordinary interface image")
            require(exports and all(e["type"] and e["line"] > 0 and e["column"] > 0 and e["file"] for e in exports),
                    "missing typed export location")
        interface[name] = exports
        inputs[name] = {source, *(p for p in deps if p.suffix != ".bmi")}
        artifacts[name] = obj
        return obj

    def reject(name, contents, edge, reason, *, image=None, extra=(), as_provider=False):
        source = put(name + (".cppm" if as_provider else ".cpp"), contents)
        facts = work / (name + ".module.json")
        deps = work / (name + ".deps.json")
        diag = work / (name + ".diag.json")
        bmi = work / (name + ".bmi")
        obj = work / (name + ".o")
        flags = ["--module-ordinary", *extra, f"--dependency-facts={deps}", f"--diagnostic-facts={diag}"]
        if edge:
            path = image or work / (edge + ".bmi")
            flags.append(f"--module-import={edge}={path}")
        if as_provider:
            flags += [f"--module-provider={name}", f"--module-bmi={bmi}", f"--module-facts={facts}"]
        else:
            flags.append(f"--module-import-facts={facts}")
        result = check.run(name, [*check.base, *flags, "-c", source, "-o", obj], expected=1)
        require(not any(p.exists() for p in (facts, deps, bmi, obj)), f"failed action published {name}")
        message = result.stderr.decode(errors="replace")
        require(reason in message, (name, message))
        if not extra:
            rejection = json.loads(diag.read_text())
            require(rejection["complete"] and not rejection["accepted"] and rejection["diagnosticCount"] and
                    rejection["source"] == str(source), rejection)
        print(name, "rejected", flush=True)

    (work / "alias").mkdir()
    header = put("api.hpp", """#pragma once
#define API_PRIVATE_MACRO 99
namespace api {
struct Number { int n; };
struct Hidden { int n; };
inline int add(Number x) { return x.n + 1; }
inline int add(int x) { return x + 2; }
template<class T> using Box = T;
template<class T> inline int inside(T n) {
    Hidden h{n};
    return h.n;
}
}
""")
    build("sample.base", """module;
#include "api.hpp"
export module sample.base;
export namespace api {
using ::api::Number;
using ::api::add;
using ::api::Box;
using ::api::inside;
}
""", headers=[header])
    exports = interface["sample.base"]
    require(sorted(e["name"] for e in exports) == ["api::Box", "api::Number", "api::add", "api::add", "api::inside"] and
            len({e["type"] for e in exports if e["name"] == "api::add" and e["kind"] == "function"}) == 2, exports)
    base = [("sample.base", True)]
    build("sample.left", """module;
#include "alias/../api.hpp"
export module sample.left;
export import sample.base;
export extern "C++" { namespace api { inline int from_left(Number x) { return add(x); } } }
""", base, [header])
    build("sample.right", "export module sample.right;\nexport import sample.base;\n", base)
    build("sample.all", """export module sample.all;
export import sample.right;
export import sample.left;
""", [("sample.right", True), ("sample.left", True)])
    require(len(interface["sample.all"]) == len(exports) + 1, "diamond did not merge shared declarations")
    build("use", """import sample.all;
#ifdef API_PRIVATE_MACRO
#error provider macro leaked
#endif
int main() {
    api::Box<api::Number> v{39};
    return api::inside(api::add(api::from_left(v)));
}
""", [("sample.all", False)], consumer=True)
    check.link_and_run("ordinary", list(artifacts.values()))

    build("sample.closed", """export module sample.closed;
import sample.base;
export extern "C++" { namespace other { inline int answer() { return api::add(40); } } }
""", [("sample.base", False)])
    require([e["name"] for e in interface["sample.closed"]] == ["other::answer"], "leaked private import")
    reject("hidden", "import sample.base; api::Hidden value;", "sample.base", "undeclared name")
    reject("privateEdge", "import sample.closed; api::Number value;", "sample.closed", "undeclared name")
    reject("latePrivate", """import sample.base;
template<class T> int run(T n) { api::Hidden h{n}; return h.n; }
int main() { return run(42); }
""", "sample.base", "undeclared name")
    reject("attached", "export module attached; export namespace api { struct Local {}; }", None,
           "requires global C++ declarations or using-declarations", as_provider=True)
    reject("strong", 'export module strong; export extern "C++" { int unique_owner() { return 42; } }', None,
           "strong definition", as_provider=True)
    reject("wrongName", "import forged;", "forged", "invalid ordinary module BMI", image=work / "sample.base.bmi")
    reject("wrongMode", "import sample.base;", "sample.base", "Strict", extra=["-fcx-safety=strict"])
    reject("badGlobal", "module; int x; export module badGlobal;", None,
           "global module fragment requires preprocessing directives", as_provider=True)
    reject("mismatch", "export module other;", None, "does not match the requested name", as_provider=True)
    image = work / "corrupt.bmi"
    raw = bytearray((work / "sample.base.bmi").read_bytes())
    raw[-1] ^= 1
    image.write_bytes(raw)
    reject("corruptImage", "import sample.base;", "sample.base", "invalid ordinary module BMI", image=image)
    raw = raw[:-32].replace(b"api::Number", b"api::Erased")
    image.write_bytes(raw + hashlib.sha256(raw).digest())
    reject("wrongBinding", "import sample.base;", "sample.base", "exported binding", image=image)
    header.write_text(header.read_text().replace("x.n + 1", "x.n + 9"))
    reject("stale", "import sample.base;", "sample.base", "differs from its typed interface")


if __name__ == "__main__":
    main()
