#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check real C++29 inline constants, SDK errno, ABI assertions and physical storage."""
import argparse
import copy
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
import native_self_bootstrap as b


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    args = p.parse_args()
    compiler = args.compiler.resolve(strict=True)
    work = args.directory.resolve()
    require(not work.is_relative_to(compiler.parent.parent), "choose a fresh directory outside the SDK")
    work.mkdir(parents=True)
    root, out = work / "src", work / "generation1"
    (root / "dev/src").mkdir(parents=True)
    out.mkdir()
    sdk = compiler.parent.parent / "sysroot"
    base = b.base_command(compiler, sdk, "freestanding-runtime")
    identity = b.strict_identity(compiler, sdk, "freestanding-runtime", out)
    result = dict(stage="S40strict", completeGeneration=False, actions=[], rejected=[], status="blocked")

    def record():
        (work / "observation.json").write_text(json.dumps(result, indent=2) + "\n")

    def run(label, text, expected=None):
        path = root / "dev/src" / (label + ".cpp")
        path.write_text(text + "\n")
        item = dict(id=label, source=str(path), sha256=b.sha256(path), flags=[])
        if expected is None:
            ordinary = b.compile_native_unit(root, base, out, dict(item, id=label + "_ordinary"))
            require(ordinary["accepted"], "ordinary control " + label)
        row = b.compile_native_unit(root, base, out, item, identity=identity)
        result["actions" if expected else "rejected"].append(row)
        record()
        obj = Path(row["object"])
        if expected is None:
            require(row["rc"] == 1 and not obj.exists() and not row["accepted"], "unproved " + label)
            return
        require(row["accepted"], "missing physical admission " + label)
        _, s = b.strict_safety(Path(row["safetyReport"]))
        require(s["inlineConstants"] == expected and s["inlineConstantsVerified"] == len(expected),
                "wrong inline constants " + label)
        return obj, s

    obj, summary = run("main", """#define __CX_NATIVE_SYSTEM_ABI__ 1
#include <cerrno>
static_assert(sizeof(int)==4 && sizeof(long long)==8 && sizeof(long double)==16);
static_assert(__FLT_RADIX__==2 && __DBL_MANT_DIG__==53);
int main(){return EOWNERDEAD;}
""", [{"name": "CX_EOWNERDEAD", "bits": 130}, {"name": "CX_ENOTRECOVERABLE", "bits": 131}])
    run("namespaced", """namespace n { inline constexpr int nval=0; }
inline constexpr int negative=-42;
inline constexpr unsigned positive=42u;
int example(){return n::nval;}
""", [{"name": "_ZN1n4nvalE", "bits": 0}, {"name": "negative", "bits": 0xffffffd6},
      {"name": "positive", "bits": 42}])
    for mutation in ("remove", "omit", "duplicate", "bits", "symbol", "count"):
        s = copy.deepcopy(summary)
        constants = s["inlineConstants"]
        if mutation == "remove":
            del s["inlineConstants"], s["inlineConstantsVerified"]
        elif mutation == "omit":
            constants.pop()
            s["inlineConstantsVerified"] -= 1
        elif mutation == "duplicate":
            constants[1] = constants[0]
        elif mutation == "bits":
            constants[0]["bits"] ^= 1
        elif mutation == "symbol":
            constants[0]["name"] += "_other"
        else:
            s["inlineConstantsVerified"] += 1
        require(not b.physical_elf(obj, s), "admitted " + mutation)
    # Corrupt an actual constant, without changing the original object.
    blob = obj.read_bytes()
    changed = work / "wrong-value.o"
    encoded = (131).to_bytes(4, "little")
    require(blob.count(encoded) == 1, "ambiguous errno bytes")
    changed.write_bytes(blob.replace(encoded, (132).to_bytes(4, "little")))
    require(not b.physical_elf(changed, summary), "corrupt ELF accepted")
    link = result["link"] = b.link_native_units(root, base, out, result["actions"], identity=identity)
    record()
    require(link["accepted"], "internal link")
    execution, _ = b.invoke([out / "cxc"], root / "dev", out / "execute", expected=130)
    result["execution"] = execution
    require(execution["accepted"], "unexpected executable exit")
    for label, code in (("nonconstant", "inline int x=42;"),
                        ("volatile_value", "inline constexpr volatile int x=42;"),
                        ("overaligned", "alignas(64) inline constexpr int x=42;"),
                        ("nonliteral", "inline constexpr int x=21+21;"),
                        ("cast", "inline constexpr int x=static_cast<int>(42u);"),
                        ("object_size", "inline constexpr int x=42;static_assert(sizeof(x)==4);"),
                        ("disjunction", "static_assert(1==1 || 1==2);")):
        run(label, code + "\nint main(){return 42;}")
    run("address", "inline constexpr int x=42;int main(){const int* p=&x;return *p;}")
    result["status"] = "passed"
    record()
    print("Strict inline constants returned 130, 7 physical and 8 ordinary-positive source controls refused")


if __name__ == "__main__":
    main()
