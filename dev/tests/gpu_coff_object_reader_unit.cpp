#include "native/object/coff_object.h"

#include <cassert>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

using namespace native::object;

namespace {

void put16(std::vector<uint8_t>& b, uint16_t v)
{
    b.push_back(static_cast<uint8_t>(v));
    b.push_back(static_cast<uint8_t>(v >> 8));
}

void put32(std::vector<uint8_t>& b, uint32_t v)
{
    put16(b, static_cast<uint16_t>(v));
    put16(b, static_cast<uint16_t>(v >> 16));
}

void patch(std::vector<uint8_t>& b, size_t p, uint32_t v, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) b[p + i] = static_cast<uint8_t>(v >> (8 * i));
}

void short_name(std::vector<uint8_t>& b, const std::string& name)
{
    assert(name.size() <= 8);
    b.insert(b.end(), name.begin(), name.end());
    b.insert(b.end(), 8 - name.size(), 0);
}

void symbol(std::vector<uint8_t>& b, const std::string& name, uint32_t value,
            uint16_t section, uint16_t type, uint8_t storage, uint8_t aux)
{
    short_name(b, name);
    put32(b, value);
    put16(b, section);
    put16(b, type);
    b.push_back(storage);
    b.push_back(aux);
}

// Two sections, with a section definition auxiliary record before the
// relocation targets. The string table contains both a section and symbol.
std::vector<uint8_t> fixture()
{
    std::vector<uint8_t> b;
    put16(b, 0x8664);
    put16(b, 2);
    put32(b, 0);
    put32(b, 0);
    put32(b, 5);
    put16(b, 0);
    put16(b, 0);
    short_name(b, ".text");
    put32(b, 0); put32(b, 0);
    put32(b, 40);
    put32(b, 0); put32(b, 0); put32(b, 0);
    put16(b, 3); put16(b, 0);
    put32(b, 0x60500020u);
    short_name(b, "/4");
    put32(b, 0); put32(b, 0);
    put32(b, 24);
    put32(b, 0); put32(b, 0); put32(b, 0);
    put16(b, 0); put16(b, 0);
    put32(b, 0xc0600080u);
    const uint32_t raw = static_cast<uint32_t>(b.size());
    patch(b, 20 + 20, raw, 4);
    put32(b, 0xfffffffcu);
    put32(b, 7);
    put32(b, 0xfffffff8u);
    put32(b, 0xffffffffu);
    b.insert(b.end(), 24, 0);
    const uint32_t reloc = static_cast<uint32_t>(b.size());
    patch(b, 20 + 24, reloc, 4);
    put32(b, 0); put32(b, 3); put16(b, 7);
    put32(b, 4); put32(b, 2); put16(b, 2);
    put32(b, 8); put32(b, 0); put16(b, 1);
    const uint32_t sym = static_cast<uint32_t>(b.size());
    patch(b, 8, sym, 4);
    symbol(b, ".text", 0, 1, 0, 3, 1);
    put32(b, 40); put16(b, 3); put16(b, 0);
    put32(b, 0); put16(b, 0); b.push_back(0); b.push_back(0); put16(b, 0);
    symbol(b, "local", 12, 1, 0, 3, 0);
    const std::string sec = ".long_bss_section";
    put32(b, 0); put32(b, static_cast<uint32_t>(5 + sec.size()));
    put32(b, 0); put16(b, 0); put16(b, 0x20);
    b.push_back(2); b.push_back(0);
    symbol(b, "absolute", 123, 0xffff, 0, 2, 0);
    const std::string ext = "external_long_name";
    put32(b, static_cast<uint32_t>(4 + sec.size() + 1 + ext.size() + 1));
    b.insert(b.end(), sec.begin(), sec.end()); b.push_back(0);
    b.insert(b.end(), ext.begin(), ext.end()); b.push_back(0);
    return b;
}

void rejected(const std::vector<uint8_t>& b)
{
    ObjectFile out;
    out.path = "unchanged";
    out.add_section("sentinel", SectionKind::Data, 1);
    std::string error;
    assert(!decode_coff_object(b, out, error));
    assert(!error.empty());
    assert(out.path == "unchanged" && out.sections.size() == 2);
    assert(std::string(out.string(out.sections[1].name)) == "sentinel");
}

void test_fixture()
{
    const std::vector<uint8_t> b = fixture();
    assert(is_coff_object(b));
    ObjectFile out;
    std::string error;
    const bool decoded = decode_coff_object(b, out, error);
    if (!decoded) std::fprintf(stderr, "%s\n", error.c_str());
    assert(decoded && error.empty());
    assert(out.sections.size() == 3 && out.symbols.size() == 5);
    const Section& text = out.sections[1];
    assert(text.kind == SectionKind::Text && text.align == 16 && text.size == 40);
    assert(std::string(out.string(text.name)) == ".text");
    assert(text.bytes[0] == 0xfc && text.bytes[8] == 0xf8);
    assert(out.sections[2].kind == SectionKind::Bss && out.sections[2].size == 24);
    assert(out.sections[2].align == 32 && out.sections[2].bytes.empty());
    assert(std::string(out.string(out.sections[2].name)) == ".long_bss_section");
    assert(out.symbols[1].type == SymbolType::Section && out.symbols[1].binding == Binding::Local);
    assert(out.symbols[2].binding == Binding::Local && out.symbols[2].value == 12);
    assert(out.symbols[3].binding == Binding::Global && out.symbols[3].section == kUndefinedSection);
    assert(out.symbols[3].type == SymbolType::Function);
    assert(std::string(out.symbol_name(3)) == "external_long_name");
    assert(out.symbols[4].section == kAbsoluteSection && out.symbols[4].value == 123);
    assert(text.relocations.size() == 3);
    assert(text.relocations[0].type == R_X86_64_PC32 && text.relocations[0].symbol == 3);
    assert(text.relocations[0].addend == -11);
    assert(text.relocations[1].type == R_X86_64_32 && text.relocations[1].symbol == 2);
    assert(text.relocations[1].addend == 7);
    assert(text.relocations[2].type == R_X86_64_64 && text.relocations[2].symbol == 1);
    assert(text.relocations[2].addend == -8);
    assert(out.groups.empty() && text.group == kNoGroup && out.sections[2].group == kNoGroup);
}

void test_writer_roundtrip()
{
    ObjectFile obj;
    const uint32_t sec = obj.add_section(".data.long", SectionKind::Data, 8);
    obj.sections[sec].size = 16;
    obj.sections[sec].bytes.resize(16, 0);
    Symbol s;
    s.name = obj.add_string("local_long_name");
    s.binding = Binding::Local;
    s.section = sec;
    const uint32_t local = obj.add_symbol(s);
    s.name = obj.add_string("external");
    s.binding = Binding::Global;
    s.section = kUndefinedSection;
    const uint32_t external = obj.add_symbol(s);
    obj.sections[sec].relocations.push_back({0, R_X86_64_64, local, -17});
    obj.sections[sec].relocations.push_back({8, R_X86_64_PLT32, external, -4});
    std::vector<uint8_t> b;
    std::string error;
    assert(encode_coff_object(obj, b, error));
    ObjectFile decoded;
    assert(decode_coff_object(b, decoded, error));
    assert(decoded.symbols[local].binding == Binding::Local);
    assert(decoded.symbols[external].binding == Binding::Global);
    assert(decoded.sections[sec].relocations[0].symbol == local);
    assert(decoded.sections[sec].relocations[0].addend == -17);
    assert(decoded.sections[sec].relocations[1].type == R_X86_64_PC32);
    assert(decoded.sections[sec].relocations[1].addend == -4);
}

void test_malformed()
{
    const std::vector<uint8_t> good = fixture();
    for (size_t n = 0; n < good.size(); ++n)
        rejected(std::vector<uint8_t>(good.begin(), good.begin() + n));
    std::vector<uint8_t> b = good;
    patch(b, 0, 0x14c, 2); rejected(b);
    b = good; patch(b, 16, 1, 2); rejected(b);
    b = good; patch(b, 18, 2, 2); rejected(b);
    b = good; patch(b, 2, 0xffff, 2); rejected(b);
    b = good; patch(b, 8, 0xfffffff0u, 4); rejected(b);
    b = good; patch(b, 12, 0xffffffffu, 4); rejected(b);
    b = good; patch(b, 20 + 20, 0xfffffff0u, 4); rejected(b);
    b = good; patch(b, 20 + 24, 0xfffffff0u, 4); rejected(b);
    b = good; patch(b, 20 + 36, 0x60501020u, 4); rejected(b);
    b = good; patch(b, 20 + 36, 0x61500020u, 4); rejected(b);
    b = good; b[60] = '/'; b[61] = 'x'; rejected(b);
    // The fixture's raw data starts at 100, relocations at 140,
    // and the symbol table at 170.
    b = good; patch(b, 140 + 4, 1, 4); rejected(b);
    b = good; patch(b, 140 + 8, 0x0a, 2); rejected(b);
    b = good; patch(b, 140, 39, 4); rejected(b);
    b = good; patch(b, 150, 2, 4); rejected(b);
    b = good; b[170 + 17] = 255; rejected(b);
    b = good; b[170 + 3 * 18 + 16] = 105; rejected(b);
    b = good; patch(b, 170 + 3 * 18 + 8, 4, 4);
    patch(b, 170 + 3 * 18 + 12, 0, 2); rejected(b);
    b = good; patch(b, 170 + 2 * 18 + 12, 100, 2); rejected(b);
    b = good; patch(b, 170 + 5 * 18, 3, 4); rejected(b);
    b = good; b.back() = 'x'; rejected(b);
}

void test_ordinary_section_number()
{
    auto input = fixture();
    constexpr std::size_t auxiliary = 170 + 18;
    patch(input, auxiliary + 12, 1, 2);
    ObjectFile object;
    std::string error;
    assert(decode_coff_object(input, object, error));
    assert(object.symbols[1].type == SymbolType::Section);
    input[auxiliary + 14] = 5;
    rejected(input);
    input[auxiliary + 14] = 0;
    patch(input, auxiliary + 12, 2, 2);
    rejected(input);
}

void test_image_relative_address()
{
    auto input = fixture();
    patch(input, 140 + 8, 3, 2);
    ObjectFile decoded;
    std::string error;
    assert(decode_coff_object(input, decoded, error));
    const auto& rel = decoded.sections[1].relocations[0];
    assert(rel.type == R_COFF_AMD64_ADDR32NB && rel.addend == -4);
    std::vector<uint8_t> encoded;
    assert(encode_coff_object(decoded, encoded, error));
    ObjectFile roundtrip;
    assert(decode_coff_object(encoded, roundtrip, error));
    assert(roundtrip.sections[1].relocations[0].type == R_COFF_AMD64_ADDR32NB);
    assert(roundtrip.sections[1].relocations[0].addend == -4);
}

void test_relative_variants()
{
    for (uint16_t type = 4; type <= 9; ++type)
    {
        std::vector<uint8_t> b = fixture();
        patch(b, 140 + 8, type, 2);
        ObjectFile obj;
        std::string error;
        assert(decode_coff_object(b, obj, error));
        assert(obj.sections[1].relocations[0].addend == -4 - type);
    }
}

void section_aux(std::vector<uint8_t>& b, uint32_t size, uint16_t relocations,
                 uint16_t number, uint8_t selection)
{
    put32(b, size);
    put16(b, relocations);
    put16(b, 0);
    put32(b, 0);
    put16(b, number);
    b.push_back(selection);
    b.push_back(0);
    put16(b, 0);
}

struct ComdatFixture
{
    std::vector<uint8_t> bytes;
    size_t symbols;
};

// A function COMDAT with its AMD64 unwind information and a second,
// independent function COMDAT. Section symbols and their auxiliaries occupy
// separate COFF symbol-table slots, as in compiler-generated objects.
ComdatFixture comdat_fixture()
{
    ComdatFixture f;
    auto& b = f.bytes;
    put16(b, 0x8664); put16(b, 4);
    put32(b, 0); put32(b, 0); put32(b, 10);
    put16(b, 0); put16(b, 0);
    const char* names[] = {".text", ".xdata", ".pdata", ".text"};
    const uint32_t sizes[] = {8, 4, 12, 1};
    const uint32_t flags[] = {0x60501020u, 0x40301040u, 0x40301040u, 0x60501020u};
    for (unsigned i = 0; i < 4; ++i)
    {
        short_name(b, names[i]);
        put32(b, 0); put32(b, 0); put32(b, sizes[i]);
        put32(b, 0); put32(b, 0); put32(b, 0);
        put16(b, i == 2 ? 3 : 0); put16(b, 0); put32(b, flags[i]);
    }
    patch(b, 20 + 20, static_cast<uint32_t>(b.size()), 4);
    b.insert(b.end(), 8, 0x90);
    patch(b, 60 + 20, static_cast<uint32_t>(b.size()), 4);
    b.push_back(1); b.push_back(0); b.push_back(0); b.push_back(0);
    patch(b, 100 + 20, static_cast<uint32_t>(b.size()), 4);
    put32(b, 0); put32(b, 8); put32(b, 0);
    patch(b, 140 + 20, static_cast<uint32_t>(b.size()), 4);
    b.push_back(0xc3);
    patch(b, 100 + 24, static_cast<uint32_t>(b.size()), 4);
    // ADDR32NB references the root's section symbol and the .xdata section symbol.
    put32(b, 0); put32(b, 0); put16(b, 3);
    put32(b, 4); put32(b, 0); put16(b, 3);
    put32(b, 8); put32(b, 3); put16(b, 3);
    f.symbols = b.size();
    patch(b, 8, static_cast<uint32_t>(f.symbols), 4);
    symbol(b, ".text", 0, 1, 0, 3, 1);       // COFF index 0
    section_aux(b, 8, 0, 1, 2);
    symbol(b, "func", 0, 1, 0x20, 2, 0);    // COFF index 2
    symbol(b, ".xdata", 0, 2, 0, 3, 1);    // COFF index 3
    section_aux(b, 4, 0, 1, 5);
    symbol(b, ".pdata", 0, 3, 0, 3, 1);    // COFF index 5
    section_aux(b, 12, 3, 1, 5);
    symbol(b, ".text", 0, 4, 0, 3, 1);      // COFF index 7
    section_aux(b, 1, 0, 4, 2);
    symbol(b, "other", 0, 4, 0x20, 2, 0); // COFF index 9
    put32(b, 4);
    return f;
}

void test_comdat_groups()
{
    const auto f = comdat_fixture();
    ObjectFile obj;
    std::string error;
    const bool decoded = decode_coff_object(f.bytes, obj, error);
    if (!decoded) std::fprintf(stderr, "%s\n", error.c_str());
    assert(decoded && error.empty());
    assert(obj.sections.size() == 5 && obj.symbols.size() == 7);
    assert(obj.groups.size() == 2);
    const auto& first = obj.groups[0];
    assert(first.signature == 2 && std::string(obj.symbol_name(first.signature)) == "func");
    assert(first.sections.size() == 3);
    assert(first.sections[0] == 1 && first.sections[1] == 2 && first.sections[2] == 3);
    assert(obj.sections[1].group == 0 && obj.sections[2].group == 0 && obj.sections[3].group == 0);
    assert(obj.groups[1].signature == 6 && std::string(obj.symbol_name(6)) == "other");
    assert(obj.groups[1].sections.size() == 1 && obj.groups[1].sections[0] == 4);
    assert(obj.sections[4].group == 1);
    assert(obj.sections[2].kind == SectionKind::Rodata);
    assert(obj.sections[3].kind == SectionKind::Rodata);
    assert(obj.symbols[1].type == SymbolType::Section && obj.symbols[3].type == SymbolType::Section);
    const auto& rel = obj.sections[3].relocations;
    assert(rel.size() == 3);
    assert(rel[0].type == R_COFF_AMD64_ADDR32NB && rel[0].symbol == 1 && rel[0].addend == 0);
    assert(rel[1].type == R_COFF_AMD64_ADDR32NB && rel[1].symbol == 1 && rel[1].addend == 8);
    assert(rel[2].type == R_COFF_AMD64_ADDR32NB && rel[2].symbol == 3 && rel[2].addend == 0);

    // An associative section may point through another associative section.
    auto chained = f.bytes;
    patch(chained, f.symbols + 6 * 18 + 12, 2, 2);
    ObjectFile chain;
    assert(decode_coff_object(chained, chain, error));
    assert(chain.groups.size() == 2 && chain.sections[3].group == 0);
    assert(chain.groups[0].sections.size() == 3);

    // A forward association to a later root is also valid.
    auto forward = f.bytes;
    patch(forward, f.symbols + 4 * 18 + 12, 4, 2);
    ObjectFile later;
    assert(decode_coff_object(forward, later, error));
    assert(later.sections[2].group == 1 && later.sections[4].group == 1);
    assert(later.sections[3].group == 0);
}

void test_comdat_invalid()
{
    const auto f = comdat_fixture();
    // All other COFF selection modes, including NODUPLICATES, are unsupported.
    for (uint8_t selection = 0; selection <= 8; ++selection)
    {
        if (selection == 2 || selection == 5) continue;
        auto b = f.bytes;
        b[f.symbols + 18 + 14] = selection;
        rejected(b);
        b = f.bytes;
        b[f.symbols + 4 * 18 + 14] = selection;
        rejected(b);
    }
    auto b = f.bytes;
    b[f.symbols + 4 * 18 + 14] = 255; rejected(b);
    b = f.bytes; b[f.symbols + 17] = 0; rejected(b); // missing section auxiliary
    b = f.bytes; b[f.symbols + 3 * 18 + 17] = 0; rejected(b);
    b = f.bytes; patch(b, f.symbols + 18 + 12, 4, 2); rejected(b); // invalid root number
    b = f.bytes; patch(b, f.symbols + 4 * 18 + 12, 0, 2); rejected(b);
    b = f.bytes; patch(b, f.symbols + 4 * 18 + 12, 5, 2); rejected(b);
    b = f.bytes; patch(b, f.symbols + 4 * 18 + 12, 2, 2); rejected(b); // self cycle
    b = f.bytes; patch(b, f.symbols + 4 * 18 + 12, 3, 2);
    patch(b, f.symbols + 6 * 18 + 12, 2, 2); rejected(b); // two-section cycle
    b = f.bytes; patch(b, 60 + 36, 0x40300040u, 4);
    patch(b, f.symbols + 6 * 18 + 12, 2, 2); rejected(b); // ordinary parent
    b = f.bytes; b[f.symbols + 2 * 18 + 16] = 3; rejected(b); // missing leader
    b = f.bytes; patch(b, f.symbols + 2 * 18 + 8, 1, 4); rejected(b);
    // Turn the second root's leader into another zero-offset external in root 1.
    b = f.bytes; patch(b, f.symbols + 9 * 18 + 12, 1, 2); rejected(b);
    b = f.bytes; patch(b, 100 + 24, 0xfffffff0u, 4); rejected(b);
    b = f.bytes;
    const size_t reloc = 20 + 4 * 40 + 8 + 4 + 12 + 1;
    patch(b, reloc + 4, 4, 4); rejected(b); // auxiliary relocation target
}

} // namespace

int main()
{
    test_fixture();
    test_writer_roundtrip();
    test_malformed();
    test_ordinary_section_number();
    test_relative_variants();
    test_image_relative_address();
    test_comdat_groups();
    test_comdat_invalid();
    return 0;
}
