#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""A query pair and two inline services may share the same two C functions."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_text_query_cli import MAIN, MODEL, SERVICE, USED, physical_elf
from native_self_bootstrap import checked_text_queries


def payload(path):
    # Strict emits its own line tables. Compare all loaded sections and
    # every named symbol, retaining relocation and COMDAT information.
    elf = Elf(path.read_bytes())
    rows = [(elf.names[i], sec[1:4], sec[5], sec[8:], elf.content(i))
            for i, sec in enumerate(elf.sec) if sec[2] & 2]
    require(not any(elf.rels.get(i) for i, sec in enumerate(elf.sec) if sec[2] & 2), "live relocation")
    return rows, [s for s in elf.syms if s["symbol"]]


def controls(s):
    require(checked_text_queries(s), "query evidence")
    for k in [k for k in s if k.startswith("dormantText")]:
        partial = dict(s)
        del partial[k]
        require(not checked_text_queries(partial), k)
        for v in [False, str(s[k]), -1, 0, 999]:
            if type(v) is int and v == s[k]:
                continue
            require(not checked_text_queries({**s, k: v}), k)
    if s["dormantTextBridges"]:
        require(not checked_text_queries({**s, "byteServiceClassChecks": 0}), "missing class evidence")
    for change in [{"emptyTranslationUnit": True},
                   {"dormantTextNew": 1}, {"dormantTextBridges": 1, "dormantTextBridgesAbsent": 1}]:
        require(not checked_text_queries({**s, **change}), str(change))


def clients():
    yield "extra-len", 'inline auto caller(){return std::strlen("x");}', SERVICE
    yield "extra-cmp", 'inline auto caller(){return std::memcmp("x","y",1);}', SERVICE
    yield "address-len", 'int main(){auto p=&std::strlen;return 42;}', SERVICE
    yield "address-cmp", 'int main(){auto p=&std::memcmp;return 42;}', SERVICE
    yield "address-client", 'int main(){auto p=&cx::rt::char_traits_core::length;return 42;}', SERVICE
    yield "extra-client", 'inline auto caller(){return cx::rt::char_traits_core::length("x");}', SERVICE
    yield "extra-read", 'int main(){return target_model::spelling(target_model::Target::Linux)[0];}', USED


def main():
    c = StrictCheck(__doc__)
    if not c.sysroot:
        c.base += ["-ffreestanding"]
    src = ROOT / "dev/src"
    c.base += ["-I", src]
    headers = [src / f for f in ("target_model.h", "target_model_target.h", "target_model_records.h")]
    ordinary, baseline, _ = c.compile_source("baseline", MAIN)
    require(checked_text_queries(baseline), "no query")
    body = Elf(ordinary.read_bytes()).function("main", 1)
    cases = [("target", '#include "target/target.h"\n', headers + [src / "target/target.h"])]
    for header in ("cx/char_traits_core.hpp", "string_view", "string"):
        name = header.split("/")[-1]
        include = f"#include <{header}>\n"
        cases.extend(((name + "-before", include + MODEL, headers), (name + "-after", MODEL + include, headers)))
    for name, text, inputs in cases:
        source = c.work / (name + ".cpp")
        source.write_text(text + MAIN)
        plain = source.with_suffix(".plain.o")
        c.run(name + "-ordinary", [*c.base, "-c", source, "-o", plain], 0)
        obj, s, _ = c.compile_source(name, source, project_headers=inputs)
        controls(s)
        require(s["dormantTextBridges"] == 2 and s["dormantTextLiterals"] == 25 and
                s["machineFunctions"] == 1 and s["runtimeCallChecks"] == 0 and
                physical_elf(obj, s) and exact_body(body, Elf(obj.read_bytes()).function("main", 1)) and
                payload(plain) == payload(obj), name)
        c.link_and_run(name, obj)
    prefix = MODEL + "#include <string>\n"
    count = 0
    for name, extra, reason in clients():
        source = c.work / (name + ".cpp")
        source.write_text(prefix + extra + ("\n" if "int main()" in extra else MAIN))
        c.run(name + "-plain", [*c.base, "-c", source, "-o", source.with_suffix(".plain.o")], 0)
        c.compile_source(name, source, reason)
        count += 1
    print(len(cases), "paired objects and", count, "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
