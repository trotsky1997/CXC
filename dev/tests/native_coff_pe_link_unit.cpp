#include "native/link/coff_pe_link.h"
#include "native/object/coff_object.h"

#include <cassert>
#include <cstdint>
#include <limits>
#include <vector>

namespace {
using namespace native::object;
using native::link::CoffPeImport;
using native::link::RelocationDevice;
using native::link::link_coff_pe;

std::uint32_t global_function(ObjectFile& object, const char* name, std::uint32_t section) {
    Symbol symbol;
    symbol.name = object.add_string(std::string(name));
    symbol.section = section;
    symbol.type = SymbolType::Function;
    symbol.binding = Binding::Global;
    return object.add_symbol(symbol);
}

std::uint64_t little_value(const std::vector<std::uint8_t>& bytes, std::size_t position,
                           unsigned width) {
    std::uint64_t result = 0;
    for (unsigned byte = 0; byte < width; ++byte)
        result |= static_cast<std::uint64_t>(bytes.at(position + byte)) << (8 * byte);
    return result;
}

std::vector<ObjectFile> sample() {
    std::vector<ObjectFile> objects(2);
    auto& caller = objects[0];
    const auto call_text = caller.add_section(".text", SectionKind::Text, 1);
    caller.sections[call_text].bytes = {0xe8, 0, 0, 0, 0, 0xc3};
    caller.sections[call_text].size = caller.sections[call_text].bytes.size();
    global_function(caller, "entry", call_text);
    const auto reference = global_function(caller, "implementation", kUndefinedSection);
    caller.sections[call_text].relocations.push_back({1, R_X86_64_PC32, reference, -4});

    auto& callee = objects[1];
    const auto function_text = callee.add_section(".text", SectionKind::Text, 16);
    callee.sections[function_text].bytes = {0xb8, 73, 0, 0, 0, 0xc3};
    callee.sections[function_text].size = callee.sections[function_text].bytes.size();
    global_function(callee, "implementation", function_text);
    return objects;
}

std::uint32_t section_raw(const std::vector<std::uint8_t>& bytes, std::size_t table,
                          unsigned index) {
    return static_cast<std::uint32_t>(little_value(bytes, table + index * 40 + 20, 4));
}

std::size_t raw_for_rva(const std::vector<std::uint8_t>& bytes, std::size_t table,
                        std::size_t count, std::uint64_t rva) {
    for (std::size_t i = 0; i < count; ++i) {
        const auto header = table + i * 40;
        const auto base = little_value(bytes, header + 12, 4);
        const auto size = little_value(bytes, header + 16, 4);
        if (rva >= base && rva - base < size)
            return static_cast<std::size_t>(little_value(bytes, header + 20, 4) + rva - base);
    }
    return 0;
}

void test_runtime_function_order() {
    auto objects = sample();
    auto& obj = objects.front();
    const auto unwind = obj.add_section(".xdata", SectionKind::Rodata, 4);
    obj.sections[unwind].bytes = {1, 0, 0, 0};
    obj.sections[unwind].size = 4;
    Symbol unwind_record;
    unwind_record.name = obj.add_string("unwind");
    unwind_record.section = unwind;
    unwind_record.binding = Binding::Local;
    const auto unwind_symbol = obj.add_symbol(unwind_record);
    const auto pdata = obj.add_section(".pdata", SectionKind::Rodata, 4);
    auto& table = obj.sections[pdata];
    table.bytes.resize(24);
    table.size = 24;
    const auto callee = obj.sections[1].relocations.front().symbol;
    const auto caller = 1u;
    table.relocations = {
        {0, R_COFF_AMD64_ADDR32NB, callee, 0}, {4, R_COFF_AMD64_ADDR32NB, callee, 6},
        {8, R_COFF_AMD64_ADDR32NB, unwind_symbol, 0},
        {12, R_COFF_AMD64_ADDR32NB, caller, 0}, {16, R_COFF_AMD64_ADDR32NB, caller, 6},
        {20, R_COFF_AMD64_ADDR32NB, unwind_symbol, 0}
    };
    const auto linked = link_coff_pe(objects, "entry", RelocationDevice::cpu);
    assert(linked && linked.relocations == 7);
    const auto pe = little_value(linked.image, 0x3c, 4);
    const auto opt = pe + 24;
    const auto st = opt + little_value(linked.image, pe + 20, 2);
    const auto count = little_value(linked.image, pe + 6, 2);
    const auto rva = little_value(linked.image, opt + 112 + 3 * 8, 4);
    assert(little_value(linked.image, opt + 112 + 3 * 8 + 4, 4) == 24);
    const auto table_raw = raw_for_rva(linked.image, st, count, rva);
    assert(table_raw && little_value(linked.image, table_raw, 4) == 0x1000);
    assert(little_value(linked.image, table_raw + 12, 4) == 0x1010);
    assert(little_value(linked.image, table_raw + 8, 4) == 0x2000);
}
}

int main() {
    test_runtime_function_order();
    auto objects = sample();
    const auto image = link_coff_pe(objects, "entry", RelocationDevice::cpu);
    assert(image && image.used == RelocationDevice::cpu && image.relocations == 1);
    const auto pe = little_value(image.image, 0x3c, 4);
    const auto section_table = pe + 24 + little_value(image.image, pe + 20, 2);
    const auto text = section_raw(image.image, section_table, 0);
    assert(image.image.at(text) == 0xe8);
    assert(little_value(image.image, text + 1, 4) == 11);
    assert(image.image.at(text + 16) == 0xb8);

    const auto absent_entry = link_coff_pe(objects, "missing", RelocationDevice::cpu);
    assert(!absent_entry && absent_entry.image.empty());

    auto& caller = objects[0];
    const auto data = caller.add_section(".data", SectionKind::Data, 8);
    caller.sections[data].bytes.assign(16, 0);
    caller.sections[data].size = caller.sections[data].bytes.size();
    const auto reference = caller.sections[1].relocations[0].symbol;
    caller.sections[data].relocations.push_back({0, R_X86_64_64, reference, 2});
    caller.sections[data].relocations.push_back({8, R_X86_64_64, reference, -1});
    const auto pointers = link_coff_pe(objects, "entry", RelocationDevice::cpu);
    assert(pointers && pointers.relocations == 3);
    const auto pointer_pe = little_value(pointers.image, 0x3c, 4);
    const auto optional = pointer_pe + 24;
    const auto pointer_table = optional + little_value(pointers.image, pointer_pe + 20, 2);
    const auto pointer_text = section_raw(pointers.image, pointer_table, 0);
    const auto pointer_data = section_raw(pointers.image, pointer_table, 1);
    const auto text_rva = little_value(pointers.image, pointer_table + 12, 4);
    const auto data_rva = little_value(pointers.image, pointer_table + 40 + 12, 4);
    assert(little_value(pointers.image, pointer_text + 1, 4) == 11);
    assert(little_value(pointers.image, pointer_data, 8) == 0x140000000ull + text_rva + 16 + 2);
    assert(little_value(pointers.image, pointer_data + 8, 8) == 0x140000000ull + text_rva + 16 - 1);

    // PE32+ base relocation data directory, index 5.
    const auto reloc_rva = little_value(pointers.image, optional + 112 + 5 * 8, 4);
    const auto reloc_size = little_value(pointers.image, optional + 112 + 5 * 8 + 4, 4);
    assert(reloc_rva != 0 && reloc_size >= 12);
    const auto section_count = little_value(pointers.image, pointer_pe + 6, 2);
    const auto reloc_raw = raw_for_rva(pointers.image, pointer_table, section_count, reloc_rva);
    assert(reloc_raw != 0);
    bool first_slot = false;
    bool second_slot = false;
    for (std::size_t pos = 0; pos < reloc_size;) {
        assert(reloc_size - pos >= 8);
        const auto page = little_value(pointers.image, reloc_raw + pos, 4);
        const auto size = little_value(pointers.image, reloc_raw + pos + 4, 4);
        assert(size >= 8 && size <= reloc_size - pos && size % 2 == 0);
        for (std::size_t offset = 8; offset < size; offset += 2) {
            const auto item = little_value(pointers.image, reloc_raw + pos + offset, 2);
            if ((item >> 12) == 10) {
                const auto slot = page + (item & 0xfff);
                first_slot = first_slot || slot == data_rva;
                second_slot = second_slot || slot == data_rva + 8;
            }
        }
        pos += size;
    }
    assert(first_slot && second_slot);

    caller.sections[data].relocations[1] = {4, R_X86_64_PC32, reference, -4};
    const auto overlap = link_coff_pe(objects, "entry", RelocationDevice::cpu);
    assert(!overlap && overlap.image.empty() && overlap.relocations == 0);
    assert(overlap.error == "COFF PE: overlapping relocations");

    caller.sections[data].relocations.resize(1);
    caller.sections[data].relocations[0].offset = 9;
    const auto outside = link_coff_pe(objects, "entry", RelocationDevice::cpu);
    assert(!outside && outside.image.empty());
    caller.sections[data].relocations[0].offset = 0;
    caller.sections[data].relocations[0].addend = std::numeric_limits<std::int64_t>::min();
    const auto overflow = link_coff_pe(objects, "entry", RelocationDevice::cpu);
    assert(!overflow && overflow.image.empty() && overflow.relocations == 0);
    assert(overflow.error == "COFF PE: ADDR64 overflow");
    caller.sections[data].relocations[0].addend = 0;
    caller.sections[data].relocations[0].symbol = 0;
    const auto null_target = link_coff_pe(objects, "entry", RelocationDevice::cpu);
    assert(!null_target && null_target.image.empty());

    objects = sample();
    objects[0].sections[1].relocations[0].type = R_X86_64_64;
    const auto wide_instruction = link_coff_pe(objects, "entry", RelocationDevice::cpu);
    assert(!wide_instruction && wide_instruction.image.empty());
    assert(wide_instruction.error == "COFF PE: relocation outside section");

    // A RIP-relative reference and an absolute pointer both target the IAT slot.
    std::vector<ObjectFile> imported(1);
    auto& unit = imported[0];
    const auto code = unit.add_section(".text", SectionKind::Text, 1);
    unit.sections[code].bytes = {0xff, 0x15, 0, 0, 0, 0, 0xc3};
    unit.sections[code].size = unit.sections[code].bytes.size();
    global_function(unit, "entry", code);
    const auto iat = global_function(unit, "__imp_ExitProcess", kUndefinedSection);
    unit.sections[code].relocations.push_back({2, R_X86_64_PC32, iat, -4});
    const auto ptr = unit.add_section(".data", SectionKind::Data, 8);
    unit.sections[ptr].bytes.assign(8, 0);
    unit.sections[ptr].size = 8;
    unit.sections[ptr].relocations.push_back({0, R_X86_64_64, iat, 0});
    const std::vector<CoffPeImport> imports{{"__imp_ExitProcess", {"KERNEL32.dll", "ExitProcess", 0}}};
    const auto missing = link_coff_pe(imported, "entry", RelocationDevice::cpu);
    assert(!missing && missing.image.empty());
    const auto linked = link_coff_pe(imported, "entry", RelocationDevice::cpu, imports);
    assert(linked && linked.relocations == 2);
    const auto ip = little_value(linked.image, 0x3c, 4);
    const auto opt = ip + 24;
    const auto st = opt + little_value(linked.image, ip + 20, 2);
    const auto count = little_value(linked.image, ip + 6, 2);
    const auto desc = little_value(linked.image, opt + 112 + 8, 4);
    const auto iat_rva = little_value(linked.image, opt + 112 + 12 * 8, 4);
    assert(desc && iat_rva);
    assert(little_value(linked.image, opt + 112 + 12 * 8 + 4, 4) >= 8);
    const auto dr = raw_for_rva(linked.image, st, count, desc);
    assert(dr && little_value(linked.image, dr + 16, 4) == iat_rva);
    const auto ir = raw_for_rva(linked.image, st, count, iat_rva);
    assert(ir && little_value(linked.image, ir, 8) != 0);
    const auto tr = section_raw(linked.image, st, 0);
    const auto tv = little_value(linked.image, st + 12, 4);
    assert(little_value(linked.image, tr + 2, 4) == iat_rva - (tv + 6));
    const auto pr = section_raw(linked.image, st, 1);
    assert(little_value(linked.image, pr, 8) == 0x140000000ull + iat_rva);

    auto duplicate = imports;
    duplicate.push_back(imports[0]);
    const auto repeated = link_coff_pe(imported, "entry", RelocationDevice::cpu, duplicate);
    assert(!repeated && repeated.image.empty());
    assert(repeated.error == "COFF PE: duplicate IAT symbol: __imp_ExitProcess");
    global_function(unit, "unrelated", kUndefinedSection);
    const auto unrelated = link_coff_pe(imported, "entry", RelocationDevice::cpu, imports);
    assert(!unrelated && unrelated.image.empty());
}
