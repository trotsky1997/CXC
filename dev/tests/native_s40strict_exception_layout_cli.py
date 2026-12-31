#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check cached exception subobjects, deallocation provenance and type-only layout observations."""
from native_s40strict_exception_adapter_cli import (
    ABI, MAIN, OWNER, PUBLIC, ROOT, Elf, StrictCheck, compile_case, evidence, exact_body,
    physical_elf, require,
)

NEW = "#include <new>\n"
SIZE = "static_assert(sizeof(std::runtime_error)==16);\n"
ALIGN = "static_assert(alignof(std::runtime_error)==8);\n"
BOTH = ("static_assert(sizeof(std::logic_error)==16 && alignof(std::logic_error)==8 && "
        "sizeof(std::runtime_error)==16 && alignof(std::runtime_error)==8);\n")


def refusals():
    # Only well-formed ordinary programs count as Strict counterexamples.
    for name, source in (
        ("orphan-root", "static_assert(sizeof(std::exception)==8);"),
        ("storage", "static_assert(sizeof(cx::rt::native_exception_detail::message_owner)==8);"),
        ("abi-leaf", "static_assert(sizeof(std::overflow_error)==16);"),
        ("inline-leaf", "static_assert(sizeof(std::domain_error)==16);"),
        ("unbound", "using R=std::runtime_error;static_assert(sizeof(R)==16);"),
        ("operand", "extern std::runtime_error& other; static_assert(sizeof(other)==16);"),
        ("outside", "struct Other:std::runtime_error{};"),
        ("call", 'void run(){std::domain_error live("x");}'),
        ("release", "inline void release(void* p){::operator delete(p);}"),
        ("destroy", "inline void destroy(std::domain_error* p){delete p;}"),
        ("demand", "inline auto ask(const std::string& s){return std::runtime_error(s);}"),
        ("deferred", "inline auto text(const std::logic_error& e){return e.what();}"),
        ("other-base", "struct Another:std::logic_error{using logic_error::logic_error;};"),
    ):
        yield name, NEW + PUBLIC + source
    yield "solo", "#include <exception>\n" + NEW + "static_assert(sizeof(std::exception)==8);"
    yield "no-closure", NEW + ABI + SIZE
    yield "early-demand", ABI + OWNER + BOTH
    for name, replacement in (
        ("extra-block", "block_ block_; unsigned secondary"),
        ("extra-field", "message_ message_; unsigned secondary"),
        ("public-storage", "block_ block_;public: unsigned extra"),
        ("same-size-array", "message_ message_[1]"),
        ("array-owner", "block_ block_[1]"),
        ("volatile", "block_ volatile block_"),
    ):
        yield name, NEW + "#define " + replacement + "\n" + PUBLIC


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--compile-only", action="store_true", help="cross-compile and check ELF without running")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    check.base.append("-fexceptions")
    if check.sysroot:
        components = check.sysroot / "usr/lib/cxc"
        folder = components / "freestanding-stdexcept/include/cx"
    else:
        components = ROOT / "sdk/native-minimal"
        check.base.append("-ffreestanding")
        for directory in sorted(components.glob("freestanding-*/include")):
            check.base += ["-I", directory]
        folder = check.headers / "cx"
    new = components / "freestanding-memory/include/new"
    cases = (
        ("new-first", NEW + PUBLIC),
        ("new-last", PUBLIC + NEW),
        ("abi-first", ABI + NEW + PUBLIC),
        ("overlap", NEW + OWNER + PUBLIC + NEW),
        ("runtime", PUBLIC + SIZE),
        ("alignment", PUBLIC + ALIGN),
        ("both", NEW + PUBLIC + BOTH),
        ("middle", ABI + BOTH + NEW + PUBLIC),
        ("renamed", NEW + "#define message_owner Errors\n#define block_ first\n"
         "#define message_ second\n#define domain_error Extra\n" + PUBLIC),
    )
    base, _ = compile_case(check, "base", MAIN)
    expected = Elf(base.read_bytes()).function("main", 1)
    results = {}
    for name, source in cases:
        required = [folder / "native_stdexcept_abi.hpp", folder / "native_stdexcept.hpp"]
        if NEW in source:
            required.append(new)
        obj, proof = compile_case(check, name, source + MAIN, required)
        evidence(proof, True)
        require(not proof["runtimeCallChecks"] and not proof["abiCalls"] and
                proof["functions"] == proof["machineFunctions"] == proof["abiFunctions"] == 1 and
                exact_body(expected, Elf(obj.read_bytes()).function("main", 1)) and
                physical_elf(obj, proof), name)
        tags = [{"name": "_ZSt7nothrow", "bits": 0}] if NEW in source else []
        require(proof.get("inlineTags", []) == tags, name)
        results[name] = proof
        if not args.compile_only:
            check.link_and_run(name, obj)
    require(results["both"]["constantValueChecks"] == results["new-first"]["constantValueChecks"] + 1 and
            results["both"]["lookupIdentityChecks"] == results["new-first"]["lookupIdentityChecks"] + 4,
            "four independent qualified witnesses")
    count = 0
    for name, source in refusals():
        compile_case(check, name, source + "\n" + MAIN, negative=True)
        count += 1
    print(len(cases), "cached layout and order controls,", count, "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
