#include "native/object/coff_object.h"

#include <algorithm>
#include <cstring>
#include "support/file_bytes.h"
#include <limits>
#include <map>
#include <utility>

namespace native {
namespace object {
namespace {

const uint32_t kMaxWord = 0xffffffffu;
const uint16_t kMachineAmd64 = 0x8664;
const uint16_t kAddr64 = 0x0001;
const uint16_t kAddr32 = 0x0002;
const uint16_t kAddr32Nb = 0x0003;
const uint16_t kRel32 = 0x0004;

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

void patch(std::vector<uint8_t>& b, size_t pos, uint64_t v, unsigned width)
{
    for (unsigned i = 0; i < width; ++i)
        b[pos + i] = static_cast<uint8_t>(v >> (8 * i));
}

bool fail(std::string& error, const std::string& message)
{
    error = "AMD64 COFF: " + message;
    return false;
}

bool get_name(const ObjectFile& obj, uint32_t offset, std::string& name, std::string& error)
{
    if (offset >= obj.strings.size())
        return fail(error, "string offset out of bounds");
    const auto begin = obj.strings.begin() + offset;
    const auto end = std::find(begin, obj.strings.end(), '\0');
    if (end == obj.strings.end())
        return fail(error, "unterminated name");
    name.assign(begin, end);
    return true;
}

class Names
{
public:
    Names() : bytes(4, 0) {}
    bool encode(const std::string& name, bool section, std::vector<uint8_t>& dest, std::string& error)
    {
        if (name.size() <= 8)
        {
            dest.insert(dest.end(), name.begin(), name.end());
            dest.insert(dest.end(), 8 - name.size(), 0);
            return true;
        }
        uint32_t offset;
        const auto found = offsets.find(name);
        if (found != offsets.end())
            offset = found->second;
        else
        {
            if (bytes.size() >= kMaxWord || name.size() >= kMaxWord - bytes.size())
                return fail(error, "string table too large");
            offset = static_cast<uint32_t>(bytes.size());
            offsets.emplace(name, offset);
            bytes.insert(bytes.end(), name.begin(), name.end());
            bytes.push_back(0);
        }
        if (section)
        {
            const std::string ref = "/" + std::to_string(offset);
            if (ref.size() > 8)
                return fail(error, "section name offset exceeds decimal field");
            dest.insert(dest.end(), ref.begin(), ref.end());
            dest.insert(dest.end(), 8 - ref.size(), 0);
        }
        else
        {
            put32(dest, 0);
            put32(dest, offset);
        }
        return true;
    }
    std::vector<uint8_t> bytes;
private:
    std::map<std::string, uint32_t> offsets;
};

struct EncodedSection
{
    std::vector<uint8_t> name;
    std::vector<uint8_t> data;
    std::vector<uint8_t> relocations;
    uint32_t size = 0;
    uint32_t raw = 0;
    uint32_t reloc = 0;
    uint32_t flags = 0;
    bool bss = false;
};

bool section_flags(const Section& s, uint32_t& flags, std::string& error)
{
    switch (s.kind)
    {
    case SectionKind::Text: flags = 0x60000020u; break;
    case SectionKind::Rodata: flags = 0x40000040u; break;
    case SectionKind::Data: flags = 0xc0000040u; break;
    case SectionKind::Bss: flags = 0xc0000080u; break;
    case SectionKind::Metadata: flags = 0x00100840u; break; // initialized, remove
    default: return fail(error, "unsupported section kind (including TLS and initialization arrays)");
    }
    if (s.group != kNoGroup || s.merge_size || s.merge_strings || s.elf_note)
        return fail(error, "COMDAT, merged strings and ELF notes are unsupported");
    if (!s.align || (s.align & (s.align - 1)) || s.align > 8192)
        return fail(error, "section alignment must be a power of two up to 8192");
    unsigned exponent = 0;
    for (uint64_t a = s.align; a > 1; a >>= 1)
        ++exponent;
    flags |= (exponent + 1u) << 20;
    return true;
}

bool append_relocation(const Relocation& r, EncodedSection& s, size_t symbol_count,
                       std::vector<std::pair<uint64_t, uint64_t>>& spans, std::string& error)
{
    uint16_t type;
    unsigned width;
    switch (r.type)
    {
    case R_X86_64_64: type = kAddr64; width = 8; break;
    case R_X86_64_32: type = kAddr32; width = 4; break;
    case R_COFF_AMD64_ADDR32NB: type = kAddr32Nb; width = 4; break;
    case R_X86_64_PC32:
    case R_X86_64_PLT32: type = kRel32; width = 4; break;
    default: return fail(error, "unsupported relocation type " + std::to_string(r.type));
    }
    if (!r.symbol || r.symbol >= symbol_count)
        return fail(error, "relocation symbol index out of bounds or null");
    if (s.bss || r.offset > s.data.size() || width > s.data.size() - r.offset)
        return fail(error, "relocation field outside initialized section");
    const uint64_t end = r.offset + width;
    for (const auto& span : spans)
        if (r.offset < span.second && span.first < end)
            return fail(error, "overlapping relocation fields");
    spans.emplace_back(r.offset, end);
    int64_t addend = r.addend;
    if (type == kRel32)
    {
        if (addend < static_cast<int64_t>(std::numeric_limits<int32_t>::min()) - 4 ||
            addend > static_cast<int64_t>(std::numeric_limits<int32_t>::max()) - 4)
            return fail(error, "REL32 addend out of range");
        addend += 4;
    }
    else if ((type == kAddr32 || type == kAddr32Nb) && (addend < std::numeric_limits<int32_t>::min() ||
                                  addend > static_cast<int64_t>(kMaxWord)))
        return fail(error, "ADDR32 addend out of range");
    patch(s.data, static_cast<size_t>(r.offset), static_cast<uint64_t>(addend), width);
    put32(s.relocations, static_cast<uint32_t>(r.offset));
    put32(s.relocations, r.symbol - 1);
    put16(s.relocations, type);
    return true;
}

bool append_symbol(const ObjectFile& obj, const Symbol& sym, Names& names,
                   std::vector<uint8_t>& table, std::string& error)
{
    if (sym.binding != Binding::Local && sym.binding != Binding::Global)
        return fail(error, "weak or unknown symbol binding unsupported");
    if (sym.visibility != Visibility::Default || sym.alternate_entry)
        return fail(error, "nondefault visibility or alternate entry unsupported");
    if (sym.type == SymbolType::Tls || sym.type == SymbolType::File)
        return fail(error, "TLS and file symbols unsupported");
    if (sym.type != SymbolType::None && sym.type != SymbolType::Object &&
        sym.type != SymbolType::Function && sym.type != SymbolType::Section)
        return fail(error, "unknown symbol type");
    uint16_t section;
    if (sym.section == kUndefinedSection)
    {
        if (sym.binding != Binding::Global || sym.value || sym.size || sym.type == SymbolType::Section)
            return fail(error, "invalid undefined symbol or unsupported common symbol");
        section = 0;
    }
    else if (sym.section == kAbsoluteSection)
    {
        if (sym.type == SymbolType::Section)
            return fail(error, "absolute section symbol unsupported");
        section = 0xffff;
    }
    else
    {
        if (sym.section >= obj.sections.size())
            return fail(error, "symbol section index out of bounds or unsupported common symbol");
        const uint64_t size = obj.sections[sym.section].size;
        if (sym.value > size || sym.size > size - sym.value)
            return fail(error, "symbol range outside section");
        if (sym.type == SymbolType::Section && (sym.binding != Binding::Local || sym.value || sym.size))
            return fail(error, "invalid section symbol");
        section = static_cast<uint16_t>(sym.section);
    }
    if (sym.value > kMaxWord)
        return fail(error, "symbol value exceeds 32 bits");
    std::string name;
    if (!get_name(obj, sym.name, name, error)) return false;
    if (name.empty() && sym.type == SymbolType::Section && section != 0 && section != 0xffff)
        if (!get_name(obj, obj.sections[section].name, name, error)) return false;
    if (name.empty()) return fail(error, "empty symbol name");
    if (!names.encode(name, false, table, error)) return false;
    put32(table, static_cast<uint32_t>(sym.value));
    put16(table, section);
    put16(table, sym.type == SymbolType::Function ? 0x20 : 0);
    table.push_back(sym.binding == Binding::Global ? 2 : 3);
    table.push_back(0); // auxiliary record count
    return true;
}

} // namespace

bool encode_coff_object(const ObjectFile& obj, std::vector<uint8_t>& out, std::string& error)
{
    if (obj.architecture != target_model::Architecture::X86_64)
        return fail(error, "unsupported architecture");
    if (obj.sections.empty() || obj.symbols.empty() || obj.strings.empty() || obj.strings[0] != '\0')
        return fail(error, "missing null entries");
    const Section& null_section = obj.sections[0];
    const Symbol& null_symbol = obj.symbols[0];
    if (null_section.kind != SectionKind::Null || null_section.name || null_section.size ||
        !null_section.bytes.empty() || !null_section.relocations.empty() ||
        null_symbol.name || null_symbol.section || null_symbol.value || null_symbol.size)
        return fail(error, "invalid null entries");
    if (obj.sections.size() - 1 > 32767 || obj.symbols.size() - 1 > kMaxWord)
        return fail(error, "too many sections or symbols for standard COFF");
    if (!obj.groups.empty()) return fail(error, "COMDAT groups unsupported");
    Names names;
    std::vector<EncodedSection> sections(obj.sections.size() - 1);
    for (size_t i = 1; i < obj.sections.size(); ++i)
    {
        const Section& src = obj.sections[i];
        EncodedSection& dst = sections[i - 1];
        std::string name;
        if (!get_name(obj, src.name, name, error)) return false;
        if (name.empty()) return fail(error, "empty section name");
        if (!names.encode(name, true, dst.name, error) || !section_flags(src, dst.flags, error)) return false;
        if (src.size > kMaxWord) return fail(error, "section size exceeds 32 bits");
        dst.size = static_cast<uint32_t>(src.size);
        dst.bss = src.kind == SectionKind::Bss;
        if (dst.bss ? !src.bytes.empty() : src.bytes.size() != src.size)
            return fail(error, "section size and contents disagree");
        if (dst.bss && !src.relocations.empty()) return fail(error, "BSS relocations unsupported");
        if (src.relocations.size() > 65535) return fail(error, "relocation overflow records unsupported");
        dst.data = src.bytes;
        std::vector<std::pair<uint64_t, uint64_t>> spans;
        for (const Relocation& r : src.relocations)
            if (!append_relocation(r, dst, obj.symbols.size(), spans, error)) return false;
    }
    std::vector<uint8_t> symbols;
    for (size_t i = 1; i < obj.symbols.size(); ++i)
        if (!append_symbol(obj, obj.symbols[i], names, symbols, error)) return false;

    // COFF object section VirtualSize and VirtualAddress are zero. For BSS,
    // SizeOfRawData describes the allocation and PointerToRawData is zero.
    uint64_t cursor = 20 + 40 * static_cast<uint64_t>(sections.size());
    for (EncodedSection& s : sections)
    {
        if (!s.bss && s.size)
        {
            s.raw = static_cast<uint32_t>(cursor);
            cursor += s.size;
        }
        if (cursor > kMaxWord) return fail(error, "object exceeds 32-bit file offsets");
        if (!s.relocations.empty())
        {
            s.reloc = static_cast<uint32_t>(cursor);
            cursor += s.relocations.size();
            if (cursor > kMaxWord) return fail(error, "object exceeds 32-bit file offsets");
        }
    }
    const uint32_t symptr = static_cast<uint32_t>(cursor);
    cursor += symbols.size();
    cursor += names.bytes.size();
    if (cursor > kMaxWord || cursor > std::numeric_limits<size_t>::max())
        return fail(error, "object exceeds supported file size");
    patch(names.bytes, 0, names.bytes.size(), 4);
    std::vector<uint8_t> result;
    put16(result, kMachineAmd64);
    put16(result, static_cast<uint16_t>(sections.size()));
    put32(result, 0); // deterministic timestamp
    put32(result, symptr);
    put32(result, static_cast<uint32_t>(obj.symbols.size() - 1));
    put16(result, 0); // no optional header
    put16(result, 0); // relocatable object
    for (const EncodedSection& s : sections)
    {
        result.insert(result.end(), s.name.begin(), s.name.end());
        put32(result, 0);
        put32(result, 0);
        put32(result, s.size);
        put32(result, s.raw);
        put32(result, s.reloc);
        put32(result, 0);
        put16(result, static_cast<uint16_t>(s.relocations.size() / 10));
        put16(result, 0);
        put32(result, s.flags);
    }
    for (const EncodedSection& s : sections)
    {
        result.insert(result.end(), s.data.begin(), s.data.end());
        result.insert(result.end(), s.relocations.begin(), s.relocations.end());
    }
    result.insert(result.end(), symbols.begin(), symbols.end());
    result.insert(result.end(), names.bytes.begin(), names.bytes.end());
    out.swap(result);
    error.clear();
    return true;
}

bool write_coff_object(const ObjectFile& object, const std::string& path, std::string& error)
{
    std::vector<uint8_t> bytes;
    if (!encode_coff_object(object, bytes, error)) return false;
    const auto status=cxc::support::file_bytes::write(path.c_str(),bytes.data(),bytes.size());
    if(status==cxc::support::file_bytes::Status::open_failed)return fail(error,"cannot open "+path);
    if(status!=cxc::support::file_bytes::Status::ok)return fail(error,"cannot write "+path);
    return true;
}

} // namespace object
} // namespace native
