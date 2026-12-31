#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check stream position declarations without authorizing an instantiated object."""
import re

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding", "-I", ROOT / "sdk/native-minimal/freestanding-headers/include"]
    directory = check.sysroot / "usr/lib/cxc/freestanding-string/include" if check.sysroot else check.headers
    source = (directory / "cx/native_stream_position.hpp").read_text().replace("#pragma once", "")
    renamed = re.sub(r"\b(offset_|state_|value|other|n|copy|state|streamoff|streampos)\b", r"field_\1", source)
    include = "#include <cx/native_stream_position.hpp>\n"
    policy = "#include <cx/native_char_traits.hpp>\n"
    small = (("installed", include), ("renamed", renamed), ("tag-first", policy + include),
             ("later-namespace", include + "namespace {}\n"))
    combos = (("view", "#include <string_view>\n" + include), ("span", include + "#include <span>\n"),
              ("unique", include + "#include <cx/native_unique_ptr.hpp>\n"))
    for name, text in small + combos:
        obj, proof, _ = check.compile_source(name, text + MAIN)
        require(proof["runtimeCallChecks"] == 0 and physical_elf(obj, proof), name)
        if (name, text) in small:
            require(proof["functions"] == proof["machineFunctions"] == 1
                    and [x["symbol"] for x in Elf(obj.read_bytes()).syms if x["symbol"]] == ["main"], name)
        check.link_and_run(name, obj)
    changes = (
        ("offset_=0", "offset_=1"), ("State state_{}", "State state_"),
        ("State state_{}", "int state_{}"), ("streamoff offset_", "mutable streamoff offset_"),
        ("streamoff offset_", "short offset_"), ("class fpos {", "class fpos final {"),
        ("class fpos {", "class alignas(16) fpos {"), ("public:", "int extra;\npublic:"),
        ("fpos()=default", "fpos(){}"), ("fpos(streamoff", "explicit fpos(streamoff"),
        (":offset_(value)", ":offset_(-value)"), (":offset_(value)", ":offset_(value),state_{}"),
        ("return offset_;", "return -offset_;"), ("operator streamoff", "explicit operator streamoff"),
        ("return state_;", "return State{};"), ("state_=value", "state_=state_"),
        ("state_=value", "state_=value;offset_=0"), ("offset_+=n", "offset_-=n"),
        ("offset_-=n", "offset_+=n"), ("auto copy=*this", "auto copy=fpos(offset_)"),
        ("copy+=n", "copy-=n"), ("copy-=n", "copy+=n"), ("return copy;", "return *this;"),
        ("offset_-other.offset_", "other.offset_-offset_"), ("const fpos& other", "fpos& other"),
        ("fpos<mbstate_t>", "fpos<int>"), ("using streampos=fpos<mbstate_t>;", ""),
    )
    for i, (old, new) in enumerate(changes):
        require(old in source, old)
        reject(check, f"change-{i}", source.replace(old, new) + MAIN)
    extras = ("std::streampos pos{};", "int width(){return sizeof(std::streampos);}",
              "using other=std::fpos<int>;", "using duplicate=std::streampos;",
              "template class std::fpos<mbstate_t>;",
              "long use(std::streampos p){return p+1L;}",
              "auto get=static_cast<mbstate_t(std::streampos::*)()const noexcept>(&std::streampos::state);")
    for i, extra in enumerate(extras):
        reject(check, f"extra-{i}", include + extra + MAIN)
    print(len(small + combos), "stream declarations,", len(changes) + len(extras), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
