#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Vary real counted byte readers and guards in otherwise valid C++29."""

import sys
from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk


def main():
    c = StrictCheck(__doc__)
    c.base.append("-fno-strict-aliasing")
    src = ROOT / "dev/src"
    headers = [src / path for path in ("target/target.h", "target_model.h",
                                        "target_model_records.h", "target_model_target.h")]
    original = (src / "target/target.cpp").read_text()
    names = original.replace('#include "target/target.h"', headers[0].read_text().replace("#pragma once", ""))
    names = (names.replace("namespace target {", "namespace formats {").replace("matches", "member")
             .replace("bool parse(", "bool classify(").replace("bytes", "payload"))
    for name, text, inputs in [
            ("renamed", names, headers[1:]),
            ("alphabets", original.replace("darwin20", "system21").replace("osx", "other"), headers)]:
        obj, summary, _ = c.compile_source(name, text, project_headers=inputs)
        require(summary["parserUnitRole"] == "parser" and sdk.physical_elf(obj, summary), name)

    changes = [
        ("guard", "start > size", "start < size"),
        ("wrong-end", "i == size - start ||", "i == size ||"),
        ("eager", "i == size - start ||", "i == size - start |"),
        ("past", "bytes[start + i]", "bytes[start + i + 1]"),
        ("start", "std::size_t i = 0", "std::size_t i = 1"),
        ("cursor", "++i;", "i += 2;"),
        ("key-stop", r"key[i] != '\0'", "key[i] != 'x'"),
        ("wrong-key", "!= key[i]", "!= key[i + 1]"),
        ("unterminated", '0, "macos", true', '0, bytes, true'),
        ("local-alias", "bytes = text.data()", "bytes = text.data() + 1"),
        ("length", "size = text.size()", "size = text.size() + 1"),
        ("wrap", "at < size && bytes[at] !=", "at <= size && bytes[at] !="),
        ("order", "at < size && bytes[at] ==", "bytes[at] == '-' && at < size && bytes[at] =="),
        ("skip", "++at;", "at += 2;"),
        ("prefix", 'sizeof("arm64-apple-") - 1', 'sizeof("arm64-apple-") + 1'),
        ("write-first", "prefix = 0;", "prefix = 0; result = Target::MacOS;"),
        ("extra-use", "const std::size_t size =", "(void)text.data(); const std::size_t size ="),
        ("indirect", "if (matches(bytes,", "auto test = &matches;\n\tif (test(bytes,"),
        ("recursive", "prefix = 0;", "prefix = 0; if (!size) return parse(text, result);"),
        ("entry", "static bool matches(", "bool matches("),
    ]
    for name, before, after in changes:
        require(before in original, name)
        text = original.replace(before, after, 1)
        source = c.work / (name + ".cpp")
        source.write_text(text)
        c.run(name + "-ordinary", [*c.base, "-I", src, "-c", source, "-o", c.work / (name + "-ordinary.o")], 0)
        c.compile_source(name, source, refusal="", project_headers=headers)
        require(not (c.work / (name + ".deps.json")).exists(), name)
    print("2 parser variants accepted,", len(changes), "ordinary programs refused under Strict")


if __name__ == "__main__":
    main()
