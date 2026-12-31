#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the production target header and independently typed inactive selectors."""
from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck
from native_s40strict_text_query_cli import MAIN, QUERIES, physical_elf
from native_s40strict_text_services_cli import controls, payload

START = "namespace use {using demo::Mode;"
LABEL = "inline Mode initial(){return Mode::Y;}"
RELAY = "inline const char* name(Mode x){return demo::label(x);}"
END = "}\n"
NATIVE = '#include "native/target.h"\n'


def refusals():
    for label, old, new in [
        ("runtime", "inline Mode", "Mode"),
        ("add-local", "return Mode::Y", "Mode v=Mode::Y; return v"),
        ("not-constant", "return Mode::Y", "return Mode(1)"),
        ("extra-parameter", "Mode x", "Mode x, unsigned n=0"),
        ("argument", "label(x)", "label(Mode::X)"),
        ("literal", "demo::label(x)", '"xy"'),
        ("extra-call", "return demo::label", "demo::label(x); return demo::label"),
        ("duplicate", "return demo::label(x)", "return demo::id(x)?demo::label(x):nullptr"),
        ("by-reference", "name(Mode x)", "name(Mode& x)"),
        ("alias", "using demo::Mode", "using Mode=demo::Mode"),
    ]:
        source = START + LABEL + RELAY + END
        require(source.count(old) == 1, label)
        yield label, QUERIES + source.replace(old, new) + MAIN
    for label, extra in [
        ("address", 'int main(){ auto p=&use::name;return 42;}'),
        ("ordinal-demand", 'int main(){return int(use::initial());}'),
        ("call", 'int main(){return use::name(demo::Mode::X)[0];}'),
        ("other-call", 'inline auto issue(){return demo::label(demo::Mode::X);}' + MAIN),
        ("other-take", 'int main(){auto p=&demo::label;return 42;}'),
    ]:
        yield label, QUERIES + START + LABEL + RELAY + END + extra
    yield "native-client", NATIVE + "int main(){return int(native::host_target());}"
    yield "native-forward", NATIVE + "int main(){return native::target_name(native::Target::Linux)[0];}"


def main():
    c = StrictCheck(__doc__)
    if not c.sysroot:
        c.base += ["-ffreestanding"]
    src = ROOT / "dev/src"
    c.base += ["-I", src]
    headers = [src / f for f in ("target_model.h", "target_model_target.h", "target_model_records.h",
                                 "target/target.h", "native/target.h")]
    cases = [("native", NATIVE, 2, headers)]
    for name, body, count in [("initial", LABEL, 1), ("label", RELAY, 1), ("both", RELAY + LABEL, 2),
                              ("table", LABEL + RELAY.replace("label", "id"), 2)]:
        cases.append((name, QUERIES + START + body + END, count, []))
    def ordinary(name, text):
        path = c.work / (name + ".cpp")
        path.write_text(text)
        obj = path.with_suffix(".plain.o")
        c.run(name + "-ordinary", [*c.base, "-c", path, "-o", obj], 0)
        return path, obj
    for name, text, count, inputs in cases:
        path, obj = ordinary(name, text + MAIN)
        strict, s, _ = c.compile_source(name, path, project_headers=inputs)
        controls(s)
        require(s["dormantTextRelays"] == count and s["machineFunctions"] == 1 and
                s["runtimeCallChecks"] == 0 and physical_elf(strict, s) and payload(obj) == payload(strict), name)
        if name == "native":
            require(sorted(row["bits"] for row in s["privateUnsigned"]) == [8, 9, 64, 128], name)
        c.link_and_run(name, strict)
    n = 0
    for name, text in refusals():
        path, _ = ordinary(name, text)
        reason = ("unaccounted text-query forwarder" if name in ("other-call", "other-take")
                  else "function result/arity outside native scalar scope")
        c.compile_source(name, path, reason)
        n += 1
    print(len(cases), "forwarding pairs,", n, "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
