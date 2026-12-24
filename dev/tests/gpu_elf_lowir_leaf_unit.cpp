// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/elf_lowir_leaf.hpp"
#include "gpu_compile/lowir_leaf_codegen.hpp"
#include "native/object/elf_object.h"
#include "lowir/text_reader.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

using namespace cxc::gpu_compile;

namespace {
const char source[] = R"lowir(
function @cx_elf_choose(%a : i32, %b : i32, %c : i32, %d : i32) -> i32 {
  block ^entry:
    %condition = cmp lt i32 %a, %b
    %value = select i32 %condition, %c, %d
    return i32 %value
}
function @cx_elf_choose_u64(%a : i64, %b : i64, %c : i64, %d : i64) -> i64 {
  block ^entry:
    %condition = cmp uge i64 %a, %b
    %value = select i64 %condition, %c, %d
    return i64 %value
}
function @cx_elf_choose_three(%a : i32, %b : i32, %c : i32) -> i32 {
  block ^entry:
    %condition = cmp lt i32 %a, %b
    %value = select i32 %condition, %a, %c
    return i32 %value
}
function @cx_elf_integer_block(%a : i32, %b : i32, %c : i32, %d : i32) -> i32 {
  block ^entry:
    %sum = binary add i32 %a, %b
    %product = binary mul i32 %sum, %c
    %value = binary xor i32 %product, %d
    return i32 %value
}
function @ordinary_identity(%a : i32) -> i32 {
  block ^entry:
    return i32 %a
}
)lowir";

lowir::SymbolId symbol(const lowir::Program& program, const char* name) {
    return program.find_symbol(program.names.find(name, static_cast<unsigned>(std::strlen(name))));
}

void write_fixture(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    assert(out);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    assert(out);
}
}

void test_target(std::string_view profile, const std::filesystem::path& directory) {
    lowir::Program program;
    std::string error;
    const std::string input = "target " + std::string(profile) + " 1\n" + source;
    const bool parsed = lowir::read_program_text(program, input, "elf-leaf.lowir", error);
    if (!parsed) std::fprintf(stderr, "%s\n", error.c_str());
    assert(parsed);
    const char* names[] = {"cx_elf_choose", "cx_elf_choose_u64", "cx_elf_choose_three", "cx_elf_integer_block"};
    const char* fixtures[] = {"compare-select-32.o", "compare-select-64.o", "compare-select-three.o", "integer-block.o"};
    for (unsigned i = 0; i < 4; ++i) {
        const auto id = symbol(program, names[i]);
        assert(id < program.symbols.size());
        const auto leaf = ::gpu_compile::describe_leaf(program, id);
        assert(leaf.status == ::gpu_compile::LeafStatus::Ok);
        const bool arm = leaf.target == ::gpu_compile::Target::AArch64;
        assert(arm ? leaf.abi == ::gpu_compile::Abi::AAPCS64 :
                     leaf.target == ::gpu_compile::Target::X86_64 && leaf.abi == ::gpu_compile::Abi::SysV);
        const auto object = compile_elf_lowir_leaf(program, id, i == 1 ? Device::automatic : Device::cpu);
        if (!object) std::fprintf(stderr, "%s\n", object.error.c_str());
        assert(object && !object.value.empty());
        native::object::ObjectFile decoded;
        error.clear();
        const bool decoded_ok = native::object::decode_elf_object(object.value, decoded, error);
        if (!decoded_ok) std::fprintf(stderr, "%s\n", error.c_str());
        assert(decoded_ok);
        assert(decoded.architecture == (arm ? target_model::Architecture::AArch64 : target_model::Architecture::X86_64));
        unsigned text_index = 0;
        for (unsigned s = 1; s < decoded.sections.size(); ++s) {
            if (std::string(decoded.string(decoded.sections[s].name)) == ".text") text_index = s;
        }
        assert(text_index != 0);
        const auto& text = decoded.sections[text_index];
        assert(text.kind == native::object::SectionKind::Text && !text.bytes.empty());
        assert(text.size == text.bytes.size());
        assert(text.relocations.empty());
        bool found = false;
        for (unsigned s = 1; s < decoded.symbols.size(); ++s) {
            const auto& function = decoded.symbols[s];
            if (std::string(decoded.symbol_name(s)) != names[i]) continue;
            assert(function.binding == native::object::Binding::Global);
            assert(function.type == native::object::SymbolType::Function);
            assert(function.section == text_index && function.value == 0 && function.size == text.size);
            found = true;
        }
        assert(found);
        if (arm) {
            assert(text.bytes.size() >= 4 && text.bytes.size() % 4 == 0);
            const auto n = text.bytes.size();
            assert(text.bytes[n-4] == 0xc0 && text.bytes[n-3] == 0x03 &&
                   text.bytes[n-2] == 0x5f && text.bytes[n-1] == 0xd6);
        } else {
            assert(text.bytes.back() == 0xc3);
        }
        if (!directory.empty()) write_fixture(directory / (std::string(profile)+"-"+fixtures[i]), object.value);
        if (!gpu_backend_built()) assert(!compile_elf_lowir_leaf(program, id, Device::gpu));
    }
    const auto first = symbol(program, names[0]);
    assert(!compile_elf_lowir_leaf(program, symbol(program, "ordinary_identity"), Device::cpu));
    assert(!compile_elf_lowir_leaf(program, lowir::kNoId, Device::cpu));
    program.symbols[first].metadata.binding = ir_model::SBM_INTERNAL;
    assert(!compile_elf_lowir_leaf(program, first, Device::cpu));
    program.symbols[first].metadata.binding = ir_model::SBM_DEFAULT;
    program.symbols[first].metadata.visibility = ir_model::SV_HIDDEN;
    assert(!compile_elf_lowir_leaf(program, first, Device::cpu));
}

int main(int argc, char** argv) {
    assert(argc == 1 || argc == 2);
    std::filesystem::path directory;
    if (argc == 2) { directory = std::filesystem::u8path(argv[1]); std::filesystem::create_directories(directory); }
    test_target("linux", directory);
    test_target("aarch64", directory);
    return 0;
}
