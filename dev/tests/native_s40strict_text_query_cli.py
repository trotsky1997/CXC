#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check dormant text-query closure and exercise the target vocabulary in ordinary mode."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf

MODEL = '#include "target_model.h"\n'
COUNTS = ("Functions", "Tables", "Calls", "NotLowered", "TablesNotLowered", "CalleesNotLowered", "Literals")
OPEN = "incomplete dormant text-query"
USED = "external demand on a dormant text query"
SERVICE = "extra use of a dormant text-query C callee"

# Distinct names, table sizes, case order, delimiter width and external
# prototypes. The two declarations have no provider and cannot execute.
QUERIES = """#include <stddef.h>
extern "C" int cmp(const void*, const void*, size_t) noexcept;
extern "C" size_t width(const char*) noexcept;
namespace ops { using ::cmp; using ::width; using ::size_t; }
namespace demo {
enum class Mode : unsigned char { X, Y };
enum class Kind : unsigned char { Unknown, Name, File };
inline const char* label(Mode x) {
    switch (x) {
        case Mode::Y: return "yv";
        case Mode::X: return "xv";
    }
    return "";
}
inline const char* id(Mode k) {
    static const char* const ids[] = { "x", "y" };
    if (static_cast<unsigned>(k) >= sizeof(ids) / sizeof(ids[0])) return "";
    return ids[static_cast<unsigned>(k)];
}
inline Kind decode(const char* str, ops::size_t count) {
    if (count > 2 && ops::cmp(str, ".", 1) == 0 && ops::cmp(str + count - 1, ".", 1) == 0) {
        str += 1;
        count -= 2;
    }
    static const char* const words[] = { "name", "file" };
    for (unsigned n = 0; n < 2; ++n)
        if (ops::width(words[n]) == count && ops::cmp(words[n], str, count) == 0)
            return static_cast<Kind>(n + 1);
    return Kind::Unknown;
}
}
"""

EXECUTION = """bool same(const char* a,const char* b){
    while(*a && *a==*b){++a;++b;}
    return *a==*b;
}
int main(){
    static const char* const commands[]={"linux","macos","wasm32-unknown-unknown","wasm32-wasip1",
        "wasm32-unknown-emscripten","aarch64-linux-gnu","arm64-apple-macos11","i386-linux-gnu","wasm64-unknown-unknown"};
    static const char* const profiles[]={"linux","macos","wasm32","wasi","emscripten","aarch64","arm64_macos","i386","wasm64"};
    for(unsigned i=0;i<256;++i){
        auto item=static_cast<target_model::Target>(i);
        if(!same(target_model::spelling(item),i<9?commands[i]:""))return 1;
        if(!same(target_model::lowir_spelling(item),i<9?profiles[i]:""))return 2;
    }
"""
ATTRIBUTES = """    using A=target_model::WasmFunctionAttribute;
    if(target_model::wasm_function_attribute("import_module",13)!=A::ImportModule)return 3;
    if(target_model::wasm_function_attribute("import_name",11)!=A::ImportName)return 4;
    if(target_model::wasm_function_attribute("__export_name__",15)!=A::ExportName)return 5;
    if(target_model::wasm_function_attribute("____",4)!=A::None)return 6;
    if(target_model::wasm_function_attribute("import_name",10)!=A::None)return 7;
    if(target_model::wasm_function_attribute("",0)!=A::None)return 8;
"""


def mutations():
    yield "missing-label", 'case Mode::Y: return "yv";', ''
    yield "numeric-label", "case Mode::Y:", "case static_cast<Mode>(1):"
    yield "no-default", 'return "";\n}', 'return "other";\n}'
    yield "embedded-zero", 'return "xv";', 'return "x\\0v";'
    yield "table-count", '"x", "y"', '"x"'
    yield "table-writeable", "* const ids", "* ids"
    yield "table-local", "static const char* const ids", "const char* const ids"
    yield "unchecked-index", 'if (static_cast<unsigned>(k) >= sizeof(ids) / sizeof(ids[0])) return "";', ''
    yield "off-by-one", ">= sizeof(ids)", "> sizeof(ids)"
    yield "bad-division", "sizeof(ids[0])", "sizeof(ids)"
    yield "bad-index", "ids[static_cast<unsigned>(k)]", "ids[1+static_cast<unsigned>(k)]"
    yield "nonempty-fallback", 'sizeof(ids[0])) return "";', 'sizeof(ids[0])) return "x";'
    yield "wrong-width", "count > 2", "count > 1"
    yield "bad-suffix", 'count - 1, "."', 'count - 1, "/"'
    yield "bad-offset", "str + count - 1", "str + count"
    yield "prefix-overread", 'cmp(str, ".", 1)', 'cmp(str, ".", 2)'
    yield "mismatched-strip", "str += 1", "str += 2"
    yield "count-shrink", "count -= 2", "count -= 1"
    yield "one-past", "n < 2", "n <= 2"
    yield "late-step", "++n", "n++"
    yield "missed-step", "++n", ""
    yield "unbounded-string", "width(words[n])", "width(str)"
    yield "wrong-element", "cmp(words[n],", "cmp(words[0],"
    yield "length-reversed", "== count &&", "!= count &&"
    yield "early-compare", "== count &&", "== count ||"
    yield "wrong-count", "str, count)", "str, count+1)"
    yield "out-of-enum", "Kind>(n + 1)", "Kind>(n + 2)"
    yield "wrong-sentinel", "return Kind::Unknown", "return Kind::File"
    yield "body-step", "return Kind::Unknown", "++count; return Kind::Unknown"
    yield "opaque-definition", "char*) noexcept;", "char*) noexcept {return 7;}"
    yield "throwing-service", "size_t) noexcept;", "size_t);"
    yield "mutable-input", "const char* str", "char* str"
    yield "unqualified-call", "ops::width(", "width("


def demands():
    yield "lookup-call", 'int main(){return demo::label(demo::Mode::X)[0];}', USED
    yield "index-call", 'int main(){return demo::id(demo::Mode::Y)[0];}', USED
    yield "match-call", 'int main(){return int(demo::decode("name",4));}', USED
    yield "query-address", 'int main(){auto p=&demo::id;return 42;}', USED
    yield "extra-compare", 'int main(){return cmp("x","x",1);}', SERVICE
    yield "extra-measure", 'inline size_t extra(){return width("x");}' + MAIN, SERVICE
    yield "measure-address", 'int main(){auto p=&width;return 42;}', SERVICE


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding"]
    root = ROOT / "dev/src"
    check.base += ["-I", root]
    headers = [root / name for name in ("target_model.h", "target_model_records.h", "target_model_target.h")]
    control, baseline, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    require(not any(baseline["dormantText" + k] for k in COUNTS), "control")
    for name, text, count in (("whole", MODEL, 25), ("other", QUERIES, 10)):
        obj, s, _ = check.compile_source(name, text + MAIN, project_headers=headers if name == "whole" else ())
        elf = Elf(obj.read_bytes())
        require(tuple(s["dormantText" + k] for k in COUNTS) == (3, 2, 4, 3, 2, 2, count)
                and s["functions"] == s["machineFunctions"] == s["sourceFunctionsChecked"] == 1
                and s["runtimeCallChecks"] == s["constantCallChecks"] == 0
                and exact_body(machine, elf.function("main", 1)) and physical_elf(obj, s), name)
        constants = s.get("privateUnsigned", [])
        require(sorted(row["bits"] for row in constants) == ([8, 9, 128] if name == "whole" else [])
                and sorted(r["symbol"] for r in elf.syms if r["symbol"]) ==
                sorted(["main"] + [v["name"] for v in constants]), name)
        if name == "whole":
            require(s["selectorFunctions"] == s["selectorNotLowered"] == 17
                    and s["dormantSearchFunctions"] == s["dormantSearchNotLowered"] == 8, name)
        check.link_and_run(name, obj)

    def ordinary(label, source):
        src = check.work / (label + ".cpp")
        src.write_text(source)
        obj = src.with_suffix(".control.o")
        check.run(label + "-ordinary", [*check.base, "-c", src, "-o", obj], 0)
        return src, obj

    # Ordinary mode additionally exercises all 256 target encodings.
    # Only the installed SDK includes the actual external C providers.
    run = EXECUTION + (ATTRIBUTES if check.sysroot else "") + "return 42;}\n"
    _, obj = ordinary("active", MODEL + run)
    check.link_and_run("active", obj)
    for name, before, after in mutations():
        require(before in QUERIES, name)
        src, _ = ordinary(name, QUERIES.replace(before, after, 1) + MAIN)
        check.compile_source(name, src, OPEN)
    for name, body, reason in demands():
        src, _ = ordinary(name, QUERIES + body)
        check.compile_source(name, src, reason)
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", QUERIES + MAIN, "outside", prior)
    print("Full target header, renamed queries and ordinary target encodings checked,",
          len(list(mutations())), "mutations,", len(list(demands())), "demands, grouped refusal")


if __name__ == "__main__":
    main()
