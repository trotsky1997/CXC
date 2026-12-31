#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Namespace nominations for U8 enum output parameters and local U32 storage."""
from native_s40_check import require
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf

TYPES = "namespace codes { enum class Code : unsigned char { Good, Bad }; }"
USING = "using namespace codes;"
DECL = "bool inspect(Code& result);"
REFUSAL = "namespace directive outside checked parameter lookup"


def bridge(source=USING + DECL):
    return TYPES + "namespace reader {" + source + "}"


def main():
    c = StrictCheck(__doc__)
    good = [
        ("ordinary", bridge(), []),
        ("absolute", bridge("using namespace ::codes;" + DECL), []),
        ("other", bridge().replace("codes", "formats").replace("Code", "Format"), []),
        ("two", bridge(USING + "bool read(unsigned index, Code& out);"), []),
        ("limits", "namespace ids { const unsigned low=0, high=4294967295u; }", [0, 4294967295]),
        ("word", "#include <cstdint>\nnamespace bytes { const uint32_t width=64; }", [64]),
    ]
    bad = [
        ("unused", bridge(USING)),
        ("shadow", bridge("using Code = unsigned;" + USING + DECL)),
        ("duplicate", bridge(USING * 2 + DECL)),
        ("overloads", bridge(USING + DECL + "bool inspect(unsigned x);")),
        ("scalar", bridge(USING + "bool inspect(unsigned& result);")),
        ("rvalue", bridge(USING + "bool inspect(Code&& result);")),
        ("value", bridge(USING + "bool inspect(Code result);")),
        ("constant", bridge(USING + "bool inspect(const Code& result);")),
        ("self", TYPES + "namespace codes { " + USING + DECL + "}"),
        ("alias", TYPES + "namespace alias=codes; namespace reader {using namespace alias;" + DECL + "}"),
        ("global", TYPES + USING + DECL),
        ("chain", TYPES + "namespace a { " + USING + "}namespace b{using namespace a;" + DECL + "}"),
        ("cycle", "namespace reader{}" + TYPES + "namespace codes{using namespace reader;}"
         "namespace reader{" + USING + DECL + "}"),
    ]
    examples = [(k, text, bits, None) for k, text, bits in good]
    examples += [(k, text, None, REFUSAL) for k, text in bad]
    for name, init in [("negative", "-1"), ("too-big", "4294967296ull"), ("narrow", "4.5"),
                       ("computed", "1+2"), ("cast", "static_cast<unsigned>(64)")]:
        examples.append((name, "namespace n { const unsigned v=" + init + "; }", None,
                         "global object outside native scalar scope"))
    for name, text, bits, refusal in examples:
        src = c.work / (name + ".cpp")
        src.write_text(text + "\n" + MAIN)
        obj = src.with_suffix(".ordinary.o")
        c.run(name + "-ordinary", [*c.base, "-c", src, "-o", obj], 0)
        checked, proof, _ = c.compile_source(name, src, refusal)
        if refusal is not None:
            continue
        require(physical_elf(checked, proof) and proof["machineFunctions"] == 1 and
                sorted(r["bits"] for r in proof.get("privateUnsigned", [])) == bits, name)
        c.link_and_run(name + "-plain", obj)
        c.link_and_run(name, checked)
    print(len(good), "paired executions and", len(examples) - len(good), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
