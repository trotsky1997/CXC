// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/elf_direct_forward_call.hpp"
#include "native/object/elf_object.h"
#include "lowir/text_reader.h"
#include "aarch64/link.h"

#include <cassert>
#include <cstdio>
#include <cstring>

using namespace cxc::gpu_compile;
namespace {
lowir::SymbolId find(const lowir::Program& program, const char* name) {
    return program.find_symbol(program.names.find(name, static_cast<unsigned>(std::strlen(name))));
}
void run(const char* profile) {
    lowir::Program program;
    const std::string input = std::string("target ") + profile + R"ir( 1
declare function @helper(%a : i32, %b : i64) -> i32 [unwind=no]
declare function @sink(%a : i32) -> void [unwind=no]
function @forward(%a : i32, %b : i64) -> i32 [unwind=no] {
  block ^entry:
    %result = call i32 @helper(%a, %b)
    return i32 %result
}
function @forward_void(%a : i32) -> void [unwind=no] {
  block ^entry:
    call void @sink(%a)
    return void
}
function @swapped(%a : i32, %b : i64) -> i32 [unwind=no] {
  block ^entry:
    %result = call i32 @helper(2, %b)
    return i32 %result
}
)ir";
    std::string error;
    if (!lowir::read_program_text(program, input, "forward-call.lowir", error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        assert(false);
    }
    const bool arm = std::string(profile) == "aarch64";
    for (const auto* name : {"forward", "forward_void"}) {
        const auto object = compile_elf_direct_forward_call(program, find(program, name), Device::cpu);
        if (!object) std::fprintf(stderr, "%s\n", object.error.c_str());
        assert(object);
        native::object::ObjectFile decoded;
        assert(native::object::decode_elf_object(object.value, decoded, error));
        assert(decoded.architecture == (arm ? target_model::Architecture::AArch64 : target_model::Architecture::X86_64));
        const auto& text = decoded.sections[1];
        assert(text.kind == native::object::SectionKind::Text && text.relocations.size() == 1);
        const auto& relocation = text.relocations.front();
        assert(relocation.type == (arm ? 283u : 4u));
        assert(relocation.addend == (arm ? 0 : -4));
        assert(relocation.offset == (arm ? 4u : 5u));
        const auto& external = decoded.symbols.at(relocation.symbol);
        assert(external.section == native::object::kUndefinedSection);
        assert(std::string(decoded.symbol_name(relocation.symbol)) == (std::string(name)=="forward" ? "helper":"sink"));
    }
    assert(!compile_elf_direct_forward_call(program, find(program, "swapped"), Device::cpu));
}
}
int main() {
    run("linux");
    run("aarch64");
}
