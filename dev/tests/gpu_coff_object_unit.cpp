#include "native/object/coff_object.h"

#include <cassert>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace native::object;

namespace {

uint16_t u16(const std::vector<uint8_t>& b, size_t p)
{
    assert(p + 2 <= b.size());
    return static_cast<uint16_t>(b[p] | (static_cast<uint16_t>(b[p + 1]) << 8));
}

uint32_t u32(const std::vector<uint8_t>& b, size_t p)
{
    return static_cast<uint32_t>(u16(b, p)) | (static_cast<uint32_t>(u16(b, p + 2)) << 16);
}

uint32_t symbol(ObjectFile& obj, const char* name, Binding binding, SymbolType type,
                uint32_t section, uint64_t value = 0, uint64_t size = 0)
{
    Symbol s;
    s.name = obj.add_string(name, std::char_traits<char>::length(name));
    s.binding = binding;
    s.type = type;
    s.section = section;
    s.value = value;
    s.size = size;
    return obj.add_symbol(s);
}

void rejected(const ObjectFile& obj)
{
    std::vector<uint8_t> output(3, 0x5a);
    std::string error;
    assert(!encode_coff_object(obj, output, error));
    assert(!error.empty());
    assert(output == std::vector<uint8_t>(3, 0x5a));
}

void test_records()
{
    ObjectFile obj;
    const uint32_t text = obj.add_section(".text", SectionKind::Text, 16);
    const uint32_t ro = obj.add_section(".rdata", SectionKind::Rodata, 8);
    const uint32_t data = obj.add_section(".data", SectionKind::Data, 4);
    const uint32_t bss = obj.add_section(".bss", SectionKind::Bss, 32);
    const uint32_t meta = obj.add_section(".metadata.long", SectionKind::Metadata, 1);
    obj.sections[text].bytes.resize(12, 0);
    obj.sections[text].size = 12;
    obj.sections[ro].bytes.resize(8, 0);
    obj.sections[ro].size = 8;
    obj.sections[data].bytes.resize(4, 0);
    obj.sections[data].size = 4;
    obj.sections[bss].size = 48;
    obj.sections[meta].bytes.push_back(42);
    obj.sections[meta].size = 1;
    const uint32_t fn = symbol(obj, "arithmetic_function_long", Binding::Global, SymbolType::Function, text, 0, 12);
    const uint32_t ext = symbol(obj, "external_function_long", Binding::Global, SymbolType::Function, kUndefinedSection);
    const uint32_t local = symbol(obj, "local", Binding::Local, SymbolType::Object, data, 0, 4);
    symbol(obj, "absolute", Binding::Local, SymbolType::None, kAbsoluteSection, 123);
    obj.sections[text].relocations.push_back({0, R_X86_64_PLT32, ext, -4});
    obj.sections[text].relocations.push_back({4, R_X86_64_32, local, 7});
    obj.sections[ro].relocations.push_back({0, R_X86_64_64, fn, -8});
    std::vector<uint8_t> out;
    std::string error;
    assert(encode_coff_object(obj, out, error));
    assert(error.empty());
    assert(u16(out, 0) == 0x8664 && u16(out, 2) == 5);
    assert(u32(out, 4) == 0 && u16(out, 16) == 0);
    assert(u32(out, 12) == 4);
    const size_t th = 20, rh = 60, bh = 140, mh = 180;
    assert(u32(out, th + 8) == 0 && u32(out, th + 16) == 12);
    assert((u32(out, th + 36) & 0x00f00000u) == 0x00500000u);
    assert(u16(out, th + 32) == 2 && u16(out, rh + 32) == 1);
    const uint32_t raw = u32(out, th + 20), reloc = u32(out, th + 24);
    assert(u32(out, raw) == 0 && u32(out, raw + 4) == 7);
    assert(u32(out, reloc) == 0 && u32(out, reloc + 4) == ext - 1 && u16(out, reloc + 8) == 4);
    assert(u32(out, reloc + 10) == 4 && u32(out, reloc + 14) == local - 1 && u16(out, reloc + 18) == 2);
    const uint32_t rr = u32(out, rh + 20), relr = u32(out, rh + 24);
    assert(u32(out, rr) == 0xfffffff8u && u32(out, rr + 4) == 0xffffffffu);
    assert(u16(out, relr + 8) == 1 && u32(out, relr + 4) == fn - 1);
    assert(u32(out, bh + 16) == 48 && u32(out, bh + 20) == 0);
    assert((u32(out, bh + 36) & 0x80) != 0);
    assert(out[mh] == '/');
    const uint32_t symtab = u32(out, 8), strtab = symtab + 4 * 18;
    assert(strtab + u32(out, strtab) == out.size());
    assert(u32(out, symtab) == 0);
    const uint32_t name = u32(out, symtab + 4);
    assert(std::string(reinterpret_cast<const char*>(out.data() + strtab + name)) == "arithmetic_function_long");
    assert(u16(out, symtab + 12) == text && u16(out, symtab + 14) == 0x20 && out[symtab + 16] == 2);
    assert(u16(out, symtab + 18 + 12) == 0);
    assert(out[symtab + 36 + 16] == 3);
    assert(u16(out, symtab + 54 + 12) == 0xffff && u32(out, symtab + 54 + 8) == 123);
}

void test_errors()
{
    ObjectFile obj;
    const uint32_t text = obj.add_section(".text", SectionKind::Text, 3);
    obj.sections[text].bytes.resize(4);
    obj.sections[text].size = 4;
    rejected(obj);
    obj.sections[text].align = 4;
    const uint32_t ext = symbol(obj, "external", Binding::Global, SymbolType::None, kUndefinedSection);
    obj.sections[text].relocations.push_back({0, R_X86_64_PC32, ext, -4});
    obj.sections[text].relocations[0].addend = std::numeric_limits<int64_t>::max();
    rejected(obj);
    obj.sections[text].relocations[0].addend = -4;
    obj.sections[text].relocations[0].offset = 1;
    rejected(obj);
    obj.sections[text].relocations[0].offset = 0;
    obj.sections[text].relocations[0].type = R_X86_64_GOTPCREL;
    rejected(obj);
    obj.sections[text].relocations[0].type = R_X86_64_PC32;
    obj.sections[text].relocations.push_back({0, R_X86_64_PC32, ext, 0});
    rejected(obj);
    obj.sections[text].relocations.pop_back();
    obj.sections[text].relocations[0].symbol = 999;
    rejected(obj);
    obj.sections[text].relocations.clear();
    obj.symbols[ext].binding = Binding::Weak;
    rejected(obj);
    obj.symbols[ext].binding = Binding::Global;
    obj.sections[text].group = 0;
    rejected(obj);
    obj.sections[text].group = kNoGroup;
    obj.sections[text].kind = SectionKind::TlsData;
    rejected(obj);
    obj.sections[text].kind = SectionKind::Text;
    obj.sections[text].size = 9;
    rejected(obj);
    obj.sections[text].size = 4;
    obj.symbols[ext].name = 0xffffffffu;
    rejected(obj);
}

} // namespace

int main()
{
    test_records();
    test_errors();
    return 0;
}
