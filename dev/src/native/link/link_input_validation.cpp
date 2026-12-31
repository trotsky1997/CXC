// SPDX-License-Identifier: Apache-2.0
#include "native/link/link_input_validation.h"

#include <fstream>
#include "native/object/elf_format.h"

namespace native::link {
namespace {
using namespace object;
constexpr uint64_t kMaxAlign = 1ull << 24;
constexpr uint64_t kMaxSegment = 1ull << 46;
constexpr uint64_t kPage = 4096;
constexpr uint64_t kBase = 0x400000;

bool contains(uint64_t offset, uint64_t size, uint64_t limit)
{
    return offset <= limit && size <= limit - offset;
}
bool power_two(uint64_t value)
{
    return value && !(value & (value - 1));
}
bool unloaded(SectionKind kind)
{
    return kind == SectionKind::Null || kind == SectionKind::Metadata ||
        kind == SectionKind::MetadataStrings;
}
bool fail(std::string& error, const std::string& prefix, const std::string& message)
{
    error = prefix + message;
    return false;
}
bool add(uint64_t a, uint64_t b, uint64_t& result)
{
    if (a > UINT64_MAX - b) return false;
    result = a + b;
    return true;
}
} // namespace

int x86_relocation_width(uint32_t type)
{
    using namespace object;
    switch (type)
    {
    case R_X86_64_NONE: return 0;
    case R_X86_64_64: case R_X86_64_PC64: case R_X86_64_GOTOFF64:
    case R_X86_64_GOTPC64: return 8;
    case R_X86_64_PC32: case R_X86_64_PLT32: case R_X86_64_32:
    case R_X86_64_32S: case R_X86_64_GOTPC32: case R_X86_64_GOTPCREL:
    case R_X86_64_GOTPCRELX: case R_X86_64_REX_GOTPCRELX:
    case R_X86_64_TPOFF32: case R_X86_64_GOTTPOFF: return 4;
    case R_X86_64_16: case R_X86_64_PC16: return 2;
    case R_X86_64_8: case R_X86_64_PC8: return 1;
    default: return -1;
    }
}

bool validate_x86_link_input(const ObjectFile& file, LinkInputValidationStats& stats,
    std::string& error)
{
    const std::string prefix = file.path + ": ";
    const auto reject = [&](const std::string& message) { return fail(error, prefix, message); };
    if (file.architecture != target_model::Architecture::X86_64)
        return reject("object architecture differs from link target");
    if (file.sections.empty() || file.symbols.empty() || file.strings.empty() ||
        file.sections.size() >= UINT32_MAX || file.symbols.size() >= UINT32_MAX ||
        file.groups.size() >= UINT32_MAX || file.strings.size() > UINT32_MAX ||
        file.strings.front() != '\0' || file.strings.back() != '\0')
        return reject("invalid link object tables");
    const auto& zero_section = file.sections[0];
    const auto& zero_symbol = file.symbols[0];
    if (zero_section.kind != SectionKind::Null || zero_section.size || !zero_section.bytes.empty() ||
        !zero_section.relocations.empty() || zero_section.group != kNoGroup ||
        zero_symbol.section || zero_symbol.name || zero_symbol.value || zero_symbol.size ||
        zero_symbol.binding != Binding::Local || zero_symbol.type != SymbolType::None)
        return reject("invalid null entry in link object tables");

    // A terminal NUL guarantees every in-range name offset has a terminator.
    const auto name_valid = [&](uint32_t offset) { return offset < file.strings.size(); };
    for (uint32_t s = 1; s < file.sections.size(); ++s)
    {
        const auto& section = file.sections[s];
        ++stats.sections;
        if (!name_valid(section.name) || !power_two(section.align) || section.align > kMaxAlign)
            return reject("invalid section name or alignment at section " + std::to_string(s));
        if (section.kind > SectionKind::MetadataStrings)
            return reject("unsupported section kind at section " + std::to_string(s));
        if (section.size > kMaxSegment)
            return reject("section exceeds static link address-space limit");
        if (section.kind == SectionKind::Bss || section.kind == SectionKind::TlsBss)
        {
            if (!section.bytes.empty() || !section.relocations.empty())
                return reject("relocations or stored bytes in zero-filled storage");
        }
        else if (!unloaded(section.kind) && section.bytes.size() != section.size)
            return reject("section size differs from stored bytes at section " + std::to_string(s));
        if ((section.kind == SectionKind::InitArray || section.kind == SectionKind::FiniArray) &&
            (section.size % 8 || section.align > 8))
            return reject("invalid static initialization array extent or alignment");
        for (const auto& relocation : section.relocations)
        {
            if (unloaded(section.kind)) continue; // No load or relocation of metadata.
            ++stats.relocations;
            const int width = x86_relocation_width(relocation.type);
            if (width < 0)
                return reject("unsupported relocation type " + std::to_string(relocation.type));
            if (relocation.symbol >= file.symbols.size())
                return reject("relocation symbol outside symbol table");
            const bool tls_relocation = relocation.type == R_X86_64_TPOFF32 ||
                relocation.type == R_X86_64_GOTTPOFF;
            const bool tls_symbol = file.symbols[relocation.symbol].type == SymbolType::Tls;
            if (relocation.type != R_X86_64_NONE && tls_relocation != tls_symbol)
                return reject("TLS relocation does not match its symbol storage kind");
            if (!contains(relocation.offset, static_cast<uint64_t>(width), section.size))
                return reject("relocation outside its section");
            stats.relocation_bytes += static_cast<uint64_t>(width);
        }
    }

    for (uint32_t s = 1; s < file.symbols.size(); ++s)
    {
        const auto& symbol = file.symbols[s];
        ++stats.symbols;
        if (!name_valid(symbol.name) || symbol.binding > Binding::Weak ||
            symbol.type > SymbolType::Tls || symbol.visibility > Visibility::Protected)
            return reject("invalid symbol name or attributes at symbol " + std::to_string(s));
        if (symbol.type == SymbolType::Tls &&
            (symbol.section == kCommonSection || symbol.section == kAbsoluteSection))
            return reject("TLS symbol has no actual per-thread storage section");
        if (symbol.section == kCommonSection)
        {
            if (symbol.binding == Binding::Local ||
                (symbol.value && (!power_two(symbol.value) || symbol.value > kMaxAlign)) ||
                symbol.size > kMaxSegment)
                return reject("invalid common symbol extent or alignment");
        }
        else if (symbol.section != kUndefinedSection && symbol.section != kAbsoluteSection)
        {
            if (symbol.section >= file.sections.size())
                return reject("symbol section index out of range");
            const auto& section = file.sections[symbol.section];
            const bool tls_section = section.kind == SectionKind::TlsData || section.kind == SectionKind::TlsBss;
            if ((symbol.type == SymbolType::Tls && !tls_section) ||
                (tls_section && symbol.type != SymbolType::Tls && symbol.type != SymbolType::Section))
                return reject("TLS symbol and defining section storage kind disagree");
            if (!unloaded(section.kind) && !contains(symbol.value, symbol.size, section.size))
                return reject("symbol extent outside its section");
        }
    }

    // Group ranges must be unique across all groups; the member list is the
    // linker's authority. A present reverse index must agree with that list.
    std::vector<uint32_t> groups(file.sections.size(), kNoGroup);
    for (uint32_t g = 0; g < file.groups.size(); ++g)
    {
        const auto& group = file.groups[g];
        ++stats.groups;
        if (group.signature == 0 || group.signature >= file.symbols.size())
            return reject("invalid COMDAT group signature");
        for (uint32_t member : group.sections)
        {
            if (!member || member >= file.sections.size() || groups[member] != kNoGroup)
                return reject("invalid or repeated COMDAT group member");
            groups[member] = g;
        }
    }
    for (uint32_t s = 1; s < file.sections.size(); ++s)
        if (file.sections[s].group != kNoGroup && file.sections[s].group != groups[s])
            return reject("inconsistent COMDAT section membership");
    ++stats.objects;
    return true;
}

bool compute_x86_relocation(uint32_t type, uint64_t symbol, int64_t addend,
    uint64_t place, uint64_t got, unsigned& width, uint64_t& value)
{
    using namespace object;
    const int n = x86_relocation_width(type);
    width = 0;
    value = 0;
    if (n < 0) return false;
    width = static_cast<unsigned>(n);
    if (!width) return true;
    if (type == R_X86_64_TPOFF32) return false; // Dedicated actual TLS-offset path.
    // Keep the arithmetic in a domain that can represent any two addresses
    // and the signed addend without overflowing the host signed arithmetic.
    __int128 result = static_cast<__int128>(symbol) + addend;
    bool relative = false;
    switch (type)
    {
    case R_X86_64_GOTOFF64: result -= got; break;
    case R_X86_64_GOTPC32: case R_X86_64_GOTPC64:
        result = static_cast<__int128>(got) + addend;
        [[fallthrough]];
    case R_X86_64_PC32: case R_X86_64_PLT32: case R_X86_64_PC64:
    case R_X86_64_PC16: case R_X86_64_PC8:
    case R_X86_64_GOTPCREL: case R_X86_64_GOTPCRELX: case R_X86_64_REX_GOTPCRELX:
    case R_X86_64_GOTTPOFF:
        result -= place;
        relative = true;
        break;
    default: break;
    }
    value = static_cast<uint64_t>(result);
    if (width == 8) return true; // Full ABI word; no narrowing.
    const unsigned bits = 8 * width;
    const __int128 signed_min = -(__int128(1) << (bits - 1));
    const __int128 signed_max = (__int128(1) << (bits - 1)) - 1;
    const __int128 unsigned_max = (__int128(1) << bits) - 1;
    if (relative)
        return result >= signed_min && result <= signed_max;
    if (type == R_X86_64_32)
        return result >= 0 && result <= unsigned_max;
    // A sign-extended absolute ELF value may itself be stored as an
    // unsigned Elf64_Addr. Verify its full word before narrowing.
    if (result < INT64_MIN || result > static_cast<__int128>(UINT64_MAX))
        return false;
    const __int128 canonical = result > INT64_MAX ? result - (__int128(1) << 64) : result;
    if (type == R_X86_64_32S)
        return canonical >= signed_min && canonical <= signed_max;
    return canonical >= signed_min && canonical <= unsigned_max;
}

bool validate_x86_link_image_header(const std::vector<uint8_t>& header, uint64_t file_bytes,
    const ExecutableLayout& layout, uint64_t entry, uint64_t text_bytes,
    uint64_t rodata_bytes, uint64_t data_bytes, uint64_t bss_bytes, std::string& error)
{
    using namespace object;
    const auto reject = [&](const std::string& message) { return fail(error, "linked ELF image: ", message); };
    const unsigned expected_count = 2 + (rodata_bytes != 0) + (data_bytes != 0 || bss_bytes != 0) + layout.has_tls + (layout.shared?4:0);
    const uint64_t ph_end = kElfHeaderBytes + expected_count * kProgramHeaderBytes;
    const uint64_t header_bytes=ph_end+(layout.shared?sizeof(linux_x64_interpreter):0);
    if (layout.target != Target::Linux || layout.headers != expected_count ||
        layout.has_rodata != (rodata_bytes != 0) ||
        layout.has_data != (data_bytes != 0 || bss_bytes != 0) ||
        header.size() != header_bytes || file_bytes < header_bytes)
        return reject("unexpected header extent or segment count");
    const auto word = [&](size_t offset, unsigned size) { return get_le(header.data() + offset, size); };
    if (word(0, 4) != 0x464c457f || word(4, 1) != 2 || word(5, 1) != 1 ||
        word(6, 1) != 1 || word(7, 1) != 0 || word(16, 2) != kEtExec ||
        word(18, 2) != kEmX86_64 || word(20, 4) != 1 || word(24, 8) != entry ||
        word(32, 8) != kElfHeaderBytes || word(40, 8) != 0 || word(48, 4) != 0 ||
        word(52, 2) != kElfHeaderBytes || word(54, 2) != kProgramHeaderBytes ||
        word(56, 2) != expected_count || word(58, 2) || word(60, 2) || word(62, 2))
        return reject("unexpected ELF64 executable identity");
    uint64_t text_end = 0, text_address = 0;
    if (!text_bytes || layout.text_offset < header_bytes ||
        !add(layout.text_offset, text_bytes, text_end) ||
        !add(kBase, layout.text_offset, text_address) || text_address != layout.text_address ||
        entry < text_address || entry - text_address >= text_bytes)
        return reject("entry is outside placed executable text");

    unsigned row = 0;
    const auto view=[&](uint32_t kind,uint32_t flags,uint64_t offset,uint64_t bytes,uint64_t alignment) {
        const auto pos=kElfHeaderBytes+row++*kProgramHeaderBytes;
        uint64_t address=0;
        return add(kBase,offset,address)&&offset<=file_bytes&&bytes<=file_bytes-offset&&
            word(pos,4)==kind&&word(pos+4,4)==flags&&word(pos+8,8)==offset&&word(pos+16,8)==address&&
            word(pos+24,8)==address&&word(pos+32,8)==bytes&&word(pos+40,8)==bytes&&word(pos+48,8)==alignment;
    };
    if(layout.shared) {
        if(!view(6,4,kElfHeaderBytes,ph_end-kElfHeaderBytes,8)||
           !view(3,4,ph_end,sizeof(linux_x64_interpreter),1))
            return reject("invalid shared program headers or interpreter extent");
        for(uint64_t i=0;i<sizeof(linux_x64_interpreter);++i)
            if(header[ph_end+i]!=static_cast<uint8_t>(linux_x64_interpreter[i]))return reject("invalid shared interpreter");
    }
    uint64_t previous_mem_end = 0, previous_file_end = 0;
    const auto load = [&](uint32_t flags, uint64_t offset, uint64_t address,
        uint64_t filesz, uint64_t memsz)
    {
        const auto at = kElfHeaderBytes + row++ * kProgramHeaderBytes;
        uint64_t actual_end = 0, file_end = 0, linked_address = 0;
        if (word(at, 4) != 1 || word(at + 4, 4) != flags || word(at + 8, 8) != offset ||
            word(at + 16, 8) != address || word(at + 24, 8) != address ||
            word(at + 32, 8) != filesz || word(at + 40, 8) != memsz ||
            word(at + 48, 8) != kPage || filesz > memsz ||
            offset % kPage || address % kPage ||
            !add(kBase, offset, linked_address) || linked_address != address ||
            !add(address, memsz, actual_end) || !add(offset, filesz, file_end) ||
            address < previous_mem_end || offset < previous_file_end || file_end > file_bytes)
            return false;
        previous_mem_end = actual_end;
        previous_file_end = file_end;
        return true;
    };
    if (!load(5, 0, kBase, text_end, text_end))
        return reject("invalid or overlapping RX segment");
    if (layout.has_rodata &&
        !load(4, layout.rodata_offset, layout.rodata_address, rodata_bytes, rodata_bytes))
        return reject("invalid or overlapping readonly segment");
    uint64_t rw_filesz = 0, rw_memsz = 0;
    if (layout.has_data)
    {
        const auto at = kElfHeaderBytes + row * kProgramHeaderBytes;
        const uint64_t filesz = word(at + 32, 8);
        uint64_t data_end = 0, bss_end = 0;
        if (!add(layout.data_address, data_bytes, data_end) ||
            layout.bss_address < data_end || !add(layout.bss_address, bss_bytes, bss_end) ||
            filesz > data_bytes ||
            !load(6, layout.data_offset, layout.data_address, filesz, bss_end - layout.data_address))
            return reject("invalid or overlapping RW segment");
        rw_filesz = filesz;
        rw_memsz = bss_end - layout.data_address;
    }
    if (layout.has_tls)
    {
        const auto at = kElfHeaderBytes + row++ * kProgramHeaderBytes;
        // A PT_TLS descriptor is a template view within RW LOAD, not a
        // second overlapping load. Its initialized bytes must actually
        // be present in the file even when their trailing values are zero.
        if(!layout.has_data || !power_two(layout.tls_align) ||
           layout.tls_align > kMaxAlign || !layout.tls_memory_bytes ||
           layout.tls_file_bytes > layout.tls_memory_bytes ||
           layout.tls_address < layout.data_address || layout.tls_offset < layout.data_offset ||
           layout.tls_address % layout.tls_align || layout.tls_offset % layout.tls_align ||
           layout.tls_address-layout.data_address != layout.tls_offset-layout.data_offset ||
           !contains(layout.tls_address-layout.data_address,layout.tls_memory_bytes,rw_memsz) ||
           (layout.tls_file_bytes && !contains(layout.tls_offset-layout.data_offset,layout.tls_file_bytes,rw_filesz)) ||
           word(at,4)!=7 || word(at+4,4)!=4 || word(at+8,8)!=layout.tls_offset ||
           word(at+16,8)!=layout.tls_address || word(at+24,8)!=layout.tls_address ||
           word(at+32,8)!=layout.tls_file_bytes || word(at+40,8)!=layout.tls_memory_bytes ||
           word(at+48,8)!=layout.tls_align)
            return reject("invalid PT_TLS initialization template");
    }
    if(layout.shared) {
        if(!layout.has_data||rw_filesz!=data_bytes||!layout.dynamic_bytes||layout.dynamic_bytes%16||
           !layout.relro_bytes||layout.relro_offset%kPage||layout.relro_bytes%kPage||
           layout.relro_offset<layout.data_offset||layout.dynamic_offset<layout.relro_offset||
           !contains(layout.relro_offset-layout.data_offset,layout.relro_bytes,rw_filesz)||
           !contains(layout.dynamic_offset-layout.relro_offset,layout.dynamic_bytes,layout.relro_bytes)||
           !view(2,6,layout.dynamic_offset,layout.dynamic_bytes,8)||
           !view(0x6474e552,4,layout.relro_offset,layout.relro_bytes,1))
            return reject("invalid dynamic table or read-only relocation extent");
    }
    const auto stack = kElfHeaderBytes + row++ * kProgramHeaderBytes;
    if (row != expected_count || word(stack, 4) != 0x6474e551 || word(stack + 4, 4) != 6 ||
        word(stack + 8, 8) || word(stack + 16, 8) || word(stack + 24, 8) ||
        word(stack + 32, 8) || word(stack + 40, 8) || word(stack + 48, 8) != 16)
        return reject("missing nonexecutable GNU stack or unexpected program header");
    if (previous_file_end != file_bytes)
        return reject("file extent differs from placed load segments");
    return true;
}

bool validate_x86_link_image(const std::string& path, const ExecutableLayout& layout,
    uint64_t entry, uint64_t text_bytes, uint64_t rodata_bytes, uint64_t data_bytes,
    uint64_t bss_bytes, uint64_t& executable_bytes, std::string& error)
{
    executable_bytes = 0;
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto end = input.tellg();
    if (!input || end < 0 || layout.headers < 2 || layout.headers > (layout.shared?9u:5u))
        return fail(error, path + ": ", "cannot read linked ELF image");
    const auto file_bytes = static_cast<uint64_t>(end);
    const auto header_bytes = object::kElfHeaderBytes + layout.headers * object::kProgramHeaderBytes +
        (layout.shared?sizeof(linux_x64_interpreter):0);
    if (file_bytes < header_bytes)
        return fail(error, path + ": ", "truncated linked ELF image");
    std::vector<uint8_t> header(header_bytes);
    input.seekg(0);
    input.read(reinterpret_cast<char*>(header.data()), header.size());
    if (!input)
        return fail(error, path + ": ", "cannot read linked ELF headers");
    if (!validate_x86_link_image_header(header, file_bytes, layout, entry, text_bytes,
        rodata_bytes, data_bytes, bss_bytes, error))
        return false;
    executable_bytes = file_bytes;
    return true;
}
} // namespace native::link
