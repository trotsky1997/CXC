#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove the dormant code-unit specialization, its four defaults and its view keys."""

import json
import re
import struct

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN
from native_s40strict_string_access_cli import verify
from native_s40strict_ordering_cli import NAMES


WIDE = "#include <cx/native_code_unit_string.hpp>"
PUBLIC = "#include <string>\n"
FRONT = "#include <cx/native_stdexcept_abi.hpp>\n"


def renamed(text):
    return re.sub(r"\b(Char|Source|value_type|traits_type|allocator_type|size_type|difference_type|iterator|"
                  r"const_iterator|reference|const_reference|npos|ptr_|size_|capacity_|zero_|length_failure|"
                  r"release|initialize|take|other|count|next|first|last|prefix|suffix|u8string|u16string|"
                  r"u32string|wstring)\b", r"local_\1", text)


def variants(body):
    for label, old, new in (
        ("width", "is_same<Char,wchar_t>", "is_same<Char,char>"),
        ("guard", "::value ||", "::value &&"),
        ("guard-order", "char16_t>::value", "char32_t>::value"),
        ("guard-expression", "cx::rt::is_same<Char,char8_t>::value", "true"),
        ("policy", "using traits_type = char_traits<Char>", "using traits_type = char_traits<char>"),
        ("alloc", "using allocator_type = allocator<Char>", "using allocator_type = allocator<char>"),
        ("iterator", "using const_iterator = const Char*", "using const_iterator = Char*"),
        ("reference", "using reference = Char&", "using reference = const Char&"),
        ("index", "using size_type = size_t", "using size_type = unsigned"),
        ("offset", "using difference_type = ptrdiff_t", "using difference_type = size_t"),
        ("npos", "static_cast<size_type>(-1)", "static_cast<size_type>(-2)"),
        ("mutable", "Char* ptr_ =", "mutable Char* ptr_ ="),
        ("public-store", "private:", "public:"),
        ("size", "size_t size_ = 0", "size_t size_ = 1"),
        ("capacity", "size_t capacity_ = 0", "size_t capacity_ = 2"),
        ("zero", "Char zero_{}", "Char zero_"),
        ("terminating", "[[noreturn]]", ""),
        ("no-throw", 'throw length_error("selected code-unit string too long");', "for(;;){}"),
        ("release-test", "if (ptr_)", "if (!ptr_)"),
        ("deallocate", "capacity_ + 1", "size_ + 1"),
        ("take-pointer", "ptr_ = other.ptr_", "ptr_ = nullptr"),
        ("take-reset", "other.size_ = 0", "other.size_ = 1"),
        ("initialize-zero", "if (!count) return", "if (count) return"),
        ("initialize-length", "i < count", "i <= count"),
        ("initialize-source", "static_cast<Char>(p[i])", "static_cast<Char>(p[0])"),
        ("initialize-end", "ptr_[count] = Char{}", "ptr_[count+1] = Char{}"),
        ("default", "noexcept = default", "noexcept {}"),
        ("counted", "initialize(p, n)", "initialize(p, n+1)"),
        ("measure", "basic_string(p, traits_type::length(p))", "basic_string(p, 1)"),
        ("fill", "resize(count, c)", "resize(count+1, c)"),
        ("constraint", "__is_integral(Source)", "__is_integral(Char)"),
        ("range", "first == last", "first != last"),
        ("subtract", "last - first", "first - last"),
        ("copy-size", "other.data(), other.size()", "other.data(), other.capacity()"),
        ("move", "noexcept { take(other); }", "noexcept {}"),
        ("destructor", "~basic_string() { release(); }", "~basic_string() {}"),
        ("self-move", "this != &other", "this == &other"),
        ("move-release", "release();\n            take(other);", "take(other);\n            release();"),
        ("copy-assignment", "*this = basic_string(other)", "*this = basic_string()"),
        ("pointer-assignment", "*this = basic_string(p)", "*this = basic_string()"),
        ("view", "{data(), size_}", "{data(), capacity_}"),
        ("length", "length() const noexcept { return size_;", "length() const noexcept { return capacity_;"),
        ("limit", "/ sizeof(Char) - 1", "/ sizeof(Char)"),
        ("empty", "size_ == 0", "size_ != 0"),
        ("fallback", "ptr_ ? ptr_ : &zero_", "ptr_ ? ptr_ : nullptr"),
        ("end", "data() + size_;", "data() + capacity_;"),
        ("index-read", "return data()[i]", "return data()[0]"),
        ("prefix-zero", "size_ && traits_type::eq", "size_ || traits_type::eq"),
        ("prefix-length", "n <= size_", "n < size_"),
        ("prefix-compare", "prefix, n)", "prefix, size_)"),
        ("prefix-view", ".starts_with(prefix)", ".ends_with(prefix)"),
        ("suffix-element", "data()[size_ - 1]", "data()[size_]"),
        ("suffix-base", "data() + size_ - n", "data() + size_ + n"),
        ("suffix-size", "size_).ends_with", "capacity_).ends_with"),
        ("clear", "data()[0] = Char{}", "data()[1] = Char{}"),
        ("reserve-guard", "count <= capacity_", "count >= capacity_"),
        ("reserve-limit", "count > max_size()", "count < max_size()"),
        ("allocate", "allocate(count + 1)", "allocate(count)"),
        ("reserve-end", "i <= size_", "i < size_"),
        ("reserve-copy", "next[i] = data()[i]", "next[i] = data()[0]"),
        ("reserve-commit", "capacity_ = count", "size_ = count"),
        ("resize-value", "c = Char{}", "c = Char{1}"),
        ("resize-loop", "while (size_ < count)", "while (size_ <= count)"),
        ("resize-increment", "ptr_[size_++] = c", "ptr_[++size_] = c"),
        ("resize-end", "data()[count]", "data()[count+1]"),
        ("growth-guard", "size_ == capacity_", "size_ < capacity_"),
        ("growth-limit", "size_ == max_size()", "size_ > max_size()"),
        ("growth-bound", "max_size() / 2", "max_size() / 3"),
        ("growth-factor", "2 * size_", "3 * size_"),
        ("growth-first", "2 * size_ : 1", "2 * size_ : 0"),
        ("growth-end", "ptr_[size_] = Char{}", "ptr_[size_+1] = Char{}"),
        ("compare-size", "a.size() == b.size()", "a.size() != b.size()"),
        ("compare-owner", "a.data(), b.data()", "a.data(), a.data()"),
        ("compare-pointer", "a.data(), b, a.size()", "a.data(), b, 1"),
        ("extra", "Char zero_{};", "Char zero_{}; int extra;"),
        ("additional-alias", "using u8string =", "using Second=basic_string<char8_t>; using u8string ="),
    ):
        require(old in body, (label, old))
        yield label, body.replace(old, new, 1)
    for typename, char in (("wstring", "wchar_t"), ("u16string", "char16_t"),
                           ("u32string", "char32_t"), ("u8string", "char8_t")):
        decl = f"using {typename} = basic_string<{char}>;"
        require(decl in body, decl)
        yield "no-" + typename, body.replace(decl, "")
        yield "full-" + typename, body.replace(decl,
            f"using {typename} = basic_string<{char},char_traits<{char}>,allocator<{char}>>;")


def uses():
    for suffix, char in (("wide", "wchar_t"), ("16", "char16_t"), ("32", "char32_t"), ("8", "char8_t")):
        for what in ("basic_string", "allocator", "char_traits"):
            yield f"extra-{suffix}-{what}", f"using Extra=std::{what}<{char}>;"
    yield "layout", "static_assert(sizeof(std::u16string)>0);"
    yield "demand", "int f(){std::u16string s;return s.size();}"
    yield "take-address", "inline auto f(){return &std::u32string::capacity;}"
    yield "move-construction", "std::u8string f(){return std::u8string();}"
    yield "dependent-view", "template<class T>using Extra=std::basic_string_view<T>;"


def only_entry_and_ordering(elf, label):
    # Both objects have four comparison constants and the two integral
    # constant instantiations from the completed character allocator.
    flags = [f"_ZN2cx2rt17integral_constantIbLb{i}EE5valueE" for i in (0, 1)]
    constants = [*NAMES, *flags]
    require(sorted(row["symbol"] for row in elf.syms if row["symbol"]) == sorted(["main", *constants]), label)
    for name, value in zip(constants, (255, 0, 0, 1, 0, 1)):
        index, = [i for i, row in enumerate(elf.syms) if row["symbol"] == name]
        row = elf.syms[index]
        sec = row["sectionIndex"]
        group, = [i for i, section in enumerate(elf.sec) if section[1] == 17 and section[7] == index]
        require(row["binding"] == 2 and row["type"] == 1 and row["visibility"] == row["value"] == 0
                and row["size"] == 1 and elf.names[sec] == ".rodata" and elf.sec[sec][2] == 0x202
                and elf.sec[sec][8] == 1 and elf.content(sec) == bytes([value])
                and elf.content(group) == struct.pack("<II", 1, sec), (label, name))


def positive(check, base, label, source, required, project=()):
    verify(check, base, label, source, required, project, True)
    path = check.work / (label + ".cpp")
    ordinary = check.work / (label + ".ordinary.o")
    check.run(label + "-ordinary", [*check.base, "-c", path, "-o", ordinary], 0)
    lhs = Elf(ordinary.read_bytes())
    rhs = Elf(path.with_suffix(".o").read_bytes())
    for obj in (lhs, rhs):
        only_entry_and_ordering(obj, label)
    require(exact_body(lhs.function("main", 1), rhs.function("main", 1)), label)
    check.link_and_run(label + "-ordinary-run", ordinary)


def negative(check, label, snippet):
    reject(check, label, snippet)
    rows = [json.loads(x) for x in (check.work / (label + ".safety.jsonl")).read_text().splitlines()]
    issues = [row["message"] for row in rows if row.get("code") == "CXN0001" and row["unsupported"]]
    require(any(message in issues for message in (
        "template declaration outside native basic concrete function proof",
        "incomplete code unit string aliases",
        "type alias outside the checked native scalar type identity")), label)
    require(not (check.work / (label + ".deps.json")).exists(), label)


def main():
    check = StrictCheck(__doc__)
    if check.sysroot:
        folder = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
    else:
        check.base += ["-ffreestanding"]
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        folder = check.headers / "cx"
    owner = folder / "native_char_string.hpp"
    wide = folder / "native_code_unit_string.hpp"
    require(owner.read_bytes() == (ROOT / "sdk/runtime/include/cx" / owner.name).read_bytes(), owner)
    require(wide.read_bytes() == (ROOT / "sdk/runtime/include/cx" / wide.name).read_bytes(), wide)
    base, _, _ = check.compile_source("baseline", MAIN)
    positive(check, base, "direct", PUBLIC, [owner, wide])
    positive(check, base, "forward", FRONT + PUBLIC, [owner, wide])
    prefix = owner.read_text()
    require(prefix.count(WIDE) == 1, WIDE)
    body = wide.read_text().replace("#pragma once", "")
    alt = check.work / "alt.hpp"
    alt.write_text(prefix.replace(WIDE, renamed(body)))
    positive(check, base, "rename", '#include "alt.hpp"\n', [], [alt])
    count = 0
    for label, source in variants(body):
        (check.work / (label + ".hpp")).write_text(prefix.replace(WIDE, source))
        negative(check, label, f'#include "{label}.hpp"\n' + MAIN)
        count += 1
    for label, source in uses():
        negative(check, label, PUBLIC + source + "\n" + MAIN)
        count += 1
    print("3 dormant owner checks and", count, "ordinary-compiled Strict refusals")


if __name__ == "__main__":
    main()
