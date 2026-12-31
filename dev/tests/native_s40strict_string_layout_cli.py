#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Validate a cached Linux-x64 string layout without activating an owner."""

from native_s40strict_exception_adapter_cli import (
    ABI, MAIN, OWNER, PUBLIC, ROOT, Elf, StrictCheck, compile_case, evidence, exact_body,
    physical_elf, require,
)

SIZE = "static_assert(sizeof(std::string)==40);\n"
ALIGN = "static_assert(alignof(std::string)==8);\n"
BOTH = "static_assert(sizeof(std::string)==40 && alignof(std::string)==8);\n"
SPEC = "static_assert(sizeof(std::basic_string<char>)==40);\n"
EXPLICIT = "static_assert(alignof(std::basic_string<char>)==8);\n"


def refusals():
    # All must compile in ordinary mode. A valid assertion cannot stand in
    # for the proof of an unrelated object, dereference or method demand.
    for name, source in (
        ("mixed", "static_assert(sizeof(std::string)==40 && true);"),
        ("mixed-alias", "using T=std::string;static_assert(sizeof(T)==40);"),
        ("unevaluated", "static_assert(sizeof(std::string{})==40);"),
        ("reference", "static_assert(sizeof(const std::string&)==40);"),
        ("wide", "static_assert(sizeof(std::wstring)>0);"),
        ("unrelated", "struct Other{unsigned long x[5];};static_assert(sizeof(Other)==40);"),
        ("indirect", "struct Box{std::string value;};static_assert(sizeof(Box)==40);"),
        ("pointer", "static_assert(sizeof(std::string*)==8);"),
        ("unpaid", "inline int width(const std::string& x){return sizeof(x);}"),
        ("runtime", "unsigned long width(){return sizeof(std::string);}"),
        ("extra-request", SIZE + "void extra(std::basic_string<char>*);"),
        ("saturated", SPEC * 253),
        ("limit", SIZE * 257),
        ("owner", SIZE + "std::string live;"),
        ("borrow", BOTH + "auto view(const std::string& x){return x.data();}"),
        ("escape", ALIGN + "const char* leak(){std::string v;return v.data();}"),
        ("observe", SIZE + "auto observe(const std::string& v){return v.size();}"),
        ("construct", SIZE + 'int run(){std::string v("abc");return 42;}'),
        ("copy", SIZE + "void copy(const std::string& x){std::string v=x;}"),
        ("mutable", ALIGN + "void clear(std::string& x){x.clear();}"),
        ("address", SIZE + "auto address(){return &std::string::size;}"),
        ("borrow-body", ALIGN + "inline auto inner(const std::string& x){return x.capacity();}"),
    ):
        yield name, OWNER + source


def mutations(folder):
    backing = "owned_char_storage.hpp"
    outer = "native_char_string.hpp"
    for name, header, old, new in (
        ("same-width", backing, "size_t size_;\n    std::size_t capacity_;",
         "size_t capacity_;\n    std::size_t size_;"),
        ("swap-limit", backing, "size_t capacity_;\n    std::size_t limit_;",
         "size_t limit_;\n    std::size_t capacity_;"),
        ("redirect-size", backing, "return size_;", "return capacity_;"),
        ("redirect-capacity", backing, "return capacity_;", "return limit_;"),
        ("redirect-limit", backing, "return limit_;", "return size_;"),
        ("redirect-valid", backing, "return valid_;", "return true;"),
        ("redirect-data", backing, "const noexcept { return bytes_ ? bytes_ : &empty_; }",
         "const noexcept { return bytes_; }"),
        ("substitute", backing, "char empty_;", "char empty_; char extra_;"),
        ("same-alignment", backing, "std::size_t size_;", "alignas(8) std::size_t size_;"),
        ("mutable-valid", backing, "bool valid_;", "mutable bool valid_;"),
        ("outer-overlap", outer, "cx::rt::owned_char_storage storage_;",
         "[[no_unique_address]] cx::rt::owned_char_storage storage_;"),
        ("outer-side-effect", outer, "return storage_.size();", "return storage_.size()+1;"),
    ):
        text = (folder / header).read_text()
        require(old in text, name)
        yield name, header, text.replace(old, new, 1)


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--compile-only", action="store_true", help="emit ELF without running")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    check.base.append("-fexceptions")
    if check.sysroot:
        folder = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
    else:
        check.base.append("-ffreestanding")
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        folder = check.headers / "cx"
    required = [folder / "owned_char_storage.hpp", folder / "native_char_string.hpp"]
    cases = (
        ("dormant", OWNER),
        ("size", OWNER + SIZE),
        ("align", OWNER + ALIGN),
        ("both", OWNER + BOTH),
        ("direct", OWNER + SPEC + EXPLICIT),
        ("qualified", OWNER + SIZE.replace("std::", "::std::")),
        ("abi", ABI + OWNER + BOTH),
        ("new", "#include <new>\n" + OWNER + BOTH),
        ("adapter", PUBLIC + BOTH),
        ("after", OWNER + BOTH + PUBLIC),
        ("renamed", "#define storage_ impl_data\n#define capacity_ alloc_bytes\n"
         "#define limit_ upper\n#define empty_ zero\n" + OWNER + BOTH),
        ("bounded", OWNER + SIZE * 256),
        ("last-request", OWNER + SPEC * 252),
    )
    base, _ = compile_case(check, "base", MAIN)
    expected = Elf(base.read_bytes()).function("main", 1)
    results = {}
    for name, source in cases:
        obj, proof = compile_case(check, name, source + MAIN, required)
        evidence(proof, PUBLIC in source)
        require(not proof["runtimeCallChecks"] and not proof["abiCalls"] and
                proof["functions"] == proof["machineFunctions"] == proof["abiFunctions"] == 1 and
                exact_body(expected, Elf(obj.read_bytes()).function("main", 1)) and
                physical_elf(obj, proof), name)
        results[name] = proof
        if not args.compile_only:
            check.link_and_run(name, obj)
    for name, count in (("size", 1), ("align", 1), ("both", 2), ("bounded", 256)):
        require(results[name]["constantValueChecks"] ==
                results["dormant"]["constantValueChecks"] + count, name)
    negatives = 0
    for name, source in refusals():
        compile_case(check, name, source + "\n" + MAIN, negative=True)
        negatives += 1
    for name, header, text in mutations(folder):
        # Copy one selected real header into an ordinary project include root.
        # Never overwrite or edit an installed component.
        project = check.work / (name + "-include")
        path = project / "cx" / header
        path.parent.mkdir(parents=True)
        path.write_text(text)
        i = check.base.index("--backend=native")
        check.base.insert(i, "-I" + str(project))
        try:
            compile_case(check, name, OWNER + BOTH + MAIN, negative=True)
        finally:
            del check.base[i]
        negatives += 1
    print(len(cases), "type and layout controls,", negatives, "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
