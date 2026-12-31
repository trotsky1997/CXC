#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check bound Strict direct calls through a real installed CXC and internal link.

The two callees have identical ABI and behavior, so even an executable that
returns 42 cannot replace checking the actual relocation names and order.
"""
import argparse
import json
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
import native_self_bootstrap as bootstrap


SOURCE = """\
extern "C" int first(int x){return x;}
extern "C" int second(int x){return x;}
int main(){if(first(17)!=17)return 1; if(second(23)!=23)return 2; return first(42);}
"""


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def read_transfers(path):
    """Read this fixture's ELF64 SHT_RELA entries directly, excluding debug data."""
    data = path.read_bytes()
    require(data[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<HH", data, 16) == (1, 62),
            "expected Linux x64 relocatable object")
    start, = struct.unpack_from("<Q", data, 40)
    stride, count = struct.unpack_from("<HH", data, 58)
    require(stride == 64 and 0 < count <= 128, "bad section table")
    sections = [struct.unpack_from("<IIQQQQIIQQ", data, start + i * stride) for i in range(count)]

    def contents(section):
        offset, size = section[4:6]
        require(offset + size <= len(data), "section outside object")
        return data[offset:offset+size]

    results = []
    for section in sections:
        if section[1] != 4:
            continue
        target = sections[section[7]]
        if not target[2] & 4:
            continue
        text = contents(target)
        symbols = sections[section[6]]
        require(target[1] == 1 and section[9] == 24 and symbols[1] == 2 and symbols[9] == 24,
                "bad text RELA or symbol table")
        strings = sections[symbols[6]]
        require(strings[1] == 3, "missing symbol strings")
        names = contents(strings)
        functions = {}
        for index, (pos, info, _, code, address, size) in enumerate(
                struct.iter_unpack("<IBBHQQ", contents(symbols))):
            if info & 15 != 2:
                continue
            name = names[pos:names.index(b"\0", pos)].decode("ascii")
            require(code == section[7] and size and address + size <= len(text),
                    "function outside expected text")
            functions[index] = (name, address, address+size)
        for offset, symbol_type, addend in struct.iter_unpack("<QQq", contents(section)):
            callers = [name for name, lo, hi in functions.values() if lo < offset and offset+4 <= hi]
            require(callers == ["main"] and symbol_type & 0xffffffff == 4 and addend == -4,
                    "wrong caller, relocation type or addend")
            require(text[offset-1:offset+4] == b"\xe8\0\0\0\0", "not a direct call field")
            results.append((offset, functions[symbol_type >> 32][0]))
    results.sort()
    require(len({p for p, _ in results}) == 3 and
            [name for _, name in results] == ["first", "second", "first"],
            "missing, extra, substituted or reordered call")
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    compiler = args.compiler.resolve(strict=True)
    sysroot = compiler.parent.parent / "sysroot"
    work = args.directory.resolve()
    require(not work.is_relative_to(sysroot.parent), "use an independent output directory")
    work.mkdir(parents=True)
    root = work / "src"
    source = root / "dev/src/choices.cpp"
    source.parent.mkdir(parents=True)
    source.write_text(SOURCE)
    out = work / "generation1"
    out.mkdir()
    base = bootstrap.base_command(compiler, sysroot, "freestanding-runtime")
    identity = bootstrap.strict_identity(compiler, sysroot, "freestanding-runtime", out)
    item = dict(id="choices", source=str(source), sha256=bootstrap.sha256(source), flags=[])
    row = bootstrap.compile_native_unit(root, base, out, item, identity=identity)
    require(row["accepted"], "real Strict compilation failed")
    _, summary = bootstrap.strict_safety(Path(row["safetyReport"]))
    require(summary["abiCalls"] == summary["abiFunctions"] == summary["machineFunctions"] == 3 and
            summary["machineBranchChecks"] >= 3 and summary["machineRelocationChecks"] >= 3,
            "missing ABI or machine coverage")
    transfers = read_transfers(Path(row["object"]))
    link = bootstrap.link_native_units(root, base, out, [row], identity=identity)
    require(link["accepted"], "internal link failed")
    execution, _ = bootstrap.invoke([out / "cxc"], root / "dev", out / "execute", expected=42)
    require(execution["accepted"], "real call sequence returned the wrong result")
    observation = dict(schema="cxc.s40strict-direct-regression.v1", completeGeneration=False,
                       action=row, transfers=transfers, link=link, execution=execution)
    (work / "observation.json").write_text(json.dumps(observation, indent=2) + "\n")
    print("Native Strict bound direct calls", transfers, "returned 42")


if __name__ == "__main__":
    main()
