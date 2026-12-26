#include "native/object/coff_object.h"

#include <algorithm>
#include "support/file_bytes.h"
#include <limits>
#include <map>
#include <string>
#include <utility>

namespace native {
namespace object {
namespace {

const uint16_t kAmd64 = 0x8664;
const uint32_t kUninitialized = 0x00000080u;
const uint32_t kCode = 0x00000020u;
const uint32_t kInitialized = 0x00000040u;
const uint32_t kComdat = 0x00001000u;
const uint32_t kRelocOverflow = 0x01000000u;
const uint32_t kWrite = 0x80000000u;
const uint32_t kExecute = 0x20000000u;
const uint8_t kSelectAny = 2;
const uint8_t kSelectAssociative = 5;

uint16_t get16(const uint8_t* p)
{
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

uint32_t get32(const uint8_t* p)
{
    return static_cast<uint32_t>(get16(p)) | (static_cast<uint32_t>(get16(p + 2)) << 16);
}

uint64_t get64(const uint8_t* p)
{
    return static_cast<uint64_t>(get32(p)) | (static_cast<uint64_t>(get32(p + 4)) << 32);
}

int64_t signed32(uint32_t v)
{
    return v <= 0x7fffffffu ? static_cast<int64_t>(v) : -1 - static_cast<int64_t>(~v);
}

int64_t signed64(uint64_t v)
{
    return v <= 0x7fffffffffffffffull ? static_cast<int64_t>(v) : -1 - static_cast<int64_t>(~v);
}

bool range(size_t size, uint64_t offset, uint64_t length)
{
    return offset <= size && length <= size - offset;
}

bool fail(std::string& error, const std::string& message)
{
    error = "AMD64 COFF: " + message;
    return false;
}

struct SectionHeader
{
    uint32_t raw;
    uint32_t reloc;
    uint32_t size;
    uint16_t count;
    uint32_t flags;
};

struct ComdatDefinition
{
    bool present = false;
    uint8_t selection = 0;
    uint16_t parent = 0;
    uint32_t leader = 0;
};

class Decoder
{
public:
    Decoder(const std::vector<uint8_t>& image, std::string& error)
        : image_(image), error_(error) {}

    bool decode(ObjectFile& obj);

private:
    bool name_at(const uint8_t* p, bool section, std::string& name);
    bool add_name(const std::string& name, uint32_t& offset);
    bool read_sections();
    bool read_symbols();
    bool read_groups();
    bool read_relocations();
    bool bad(const std::string& message) { return fail(error_, message); }

    const std::vector<uint8_t>& image_;
    std::string& error_;
    ObjectFile* obj_ = nullptr;
    uint32_t symptr_ = 0;
    uint32_t symcount_ = 0;
    uint64_t strings_ = 0;
    uint32_t string_size_ = 0;
    std::vector<SectionHeader> headers_;
    std::vector<uint32_t> symbol_of_;
    std::vector<std::string> section_names_;
    std::vector<ComdatDefinition> comdats_;
    std::map<std::string, uint32_t> names_;
};

bool Decoder::name_at(const uint8_t* p, bool section, std::string& name)
{
    uint32_t offset = 0;
    bool indirect = false;
    if (section && p[0] == '/')
    {
        unsigned i = 1;
        for (; i < 8 && p[i]; ++i)
        {
            if (p[i] < '0' || p[i] > '9') return bad("invalid section name reference");
            offset = offset * 10 + static_cast<uint32_t>(p[i] - '0');
        }
        if (i == 1) return bad("empty section name reference");
        for (; i < 8; ++i)
            if (p[i]) return bad("invalid section name padding");
        indirect = true;
    }
    else if (!section && get32(p) == 0)
    {
        offset = get32(p + 4);
        indirect = true;
    }
    if (indirect)
    {
        if (offset < 4 || offset >= string_size_) return bad("string offset out of bounds");
        const size_t start = static_cast<size_t>(strings_ + offset);
        const size_t end = static_cast<size_t>(strings_ + string_size_);
        size_t pos = start;
        while (pos < end && image_[pos]) ++pos;
        if (pos == end) return bad("unterminated string table name");
        name.assign(image_.begin() + start, image_.begin() + pos);
    }
    else
    {
        unsigned n = 0;
        while (n < 8 && p[n]) ++n;
        name.assign(reinterpret_cast<const char*>(p), n);
    }
    if (name.empty()) return bad("empty name");
    return true;
}

bool Decoder::add_name(const std::string& name, uint32_t& offset)
{
    const auto it = names_.find(name);
    if (it != names_.end())
    {
        offset = it->second;
        return true;
    }
    const size_t max = std::numeric_limits<uint32_t>::max();
    if (obj_->strings.size() >= max || name.size() >= max - obj_->strings.size())
        return bad("decoded string table too large");
    offset = obj_->add_string(name);
    names_.emplace(name, offset);
    return true;
}

bool Decoder::decode(ObjectFile& obj)
{
    if (!is_coff_object(image_)) return bad("not an AMD64 relocatable object");
    obj_ = &obj;
    const uint8_t* h = image_.data();
    const uint16_t count = get16(h + 2);
    if (count > 32767 || !range(image_.size(), 20, static_cast<uint64_t>(count) * 40))
        return bad("invalid section table");
    symptr_ = get32(h + 8);
    symcount_ = get32(h + 12);
    if (symptr_)
    {
        const uint64_t table_end = 20 + static_cast<uint64_t>(count) * 40;
        if (symptr_ < table_end || !range(image_.size(), symptr_, static_cast<uint64_t>(symcount_) * 18 + 4))
            return bad("invalid symbol table");
        strings_ = symptr_ + static_cast<uint64_t>(symcount_) * 18;
        string_size_ = get32(image_.data() + static_cast<size_t>(strings_));
        if (string_size_ < 4 || !range(image_.size(), strings_, string_size_))
            return bad("invalid string table");
    }
    else if (symcount_) return bad("missing symbol table");
    headers_.reserve(count);
    section_names_.reserve(count);
    comdats_.resize(static_cast<size_t>(count) + 1);
    for (uint32_t i = 0; i < count; ++i)
    {
        const uint8_t* p = image_.data() + 20 + i * 40;
        std::string name;
        if (!name_at(p, true, name)) return false;
        if (get32(p + 8) || get32(p + 12)) return bad("nonzero object section virtual address or size");
        SectionHeader s;
        s.size = get32(p + 16);
        s.raw = get32(p + 20);
        s.reloc = get32(p + 24);
        s.count = get16(p + 32);
        s.flags = get32(p + 36);
        if (get32(p + 28) || get16(p + 34)) return bad("line number tables unsupported");
        headers_.push_back(s);
        section_names_.push_back(std::move(name));
    }
    return read_sections() && read_symbols() && read_groups() && read_relocations();
}

bool Decoder::read_sections()
{
    const uint64_t header_end = 20 + static_cast<uint64_t>(headers_.size()) * 40;
    for (size_t i = 0; i < headers_.size(); ++i)
    {
        const SectionHeader& h = headers_[i];
        const std::string& name = section_names_[i];
        if (name == ".tls" || name.compare(0, 5, ".tls$") == 0 || name.compare(0, 5, ".tls.") == 0)
            return bad("TLS sections unsupported");
        if (h.flags & kRelocOverflow) return bad("relocation overflow records unsupported");
        const uint32_t a = (h.flags >> 20) & 15;
        if (a == 15) return bad("invalid section alignment");
        const uint64_t align = a ? (uint64_t(1) << (a - 1)) : 16;
        const uint32_t content = h.flags & (kCode | kInitialized | kUninitialized);
        if (content && (content & (content - 1))) return bad("conflicting section content flags");
        SectionKind kind;
        if (content == kUninitialized) kind = SectionKind::Bss;
        else if ((h.flags & kExecute) || content == kCode) kind = SectionKind::Text;
        else if ((h.flags & 0x00000800u) || (h.flags & 0x00000200u) ||
                 (h.flags & 0x00000002u) || name.compare(0, 6, ".debug") == 0 ||
                 name == ".drectve" || name == ".llvm_addrsig") kind = SectionKind::Metadata;
        else if (content == kInitialized) kind = (h.flags & kWrite) ? SectionKind::Data : SectionKind::Rodata;
        else if (!h.size) kind = SectionKind::Metadata;
        else return bad("unsupported section content flags");
        if (name.compare(0, 5, ".CRT$") == 0 || name == ".ctors" || name == ".dtors")
            return bad("initialization sections unsupported");
        if (kind == SectionKind::Bss)
        {
            if (h.raw || h.count) return bad("BSS has raw data or relocations");
        }
        else if (h.size && (h.raw < header_end || !range(image_.size(), h.raw, h.size)))
            return bad("section data out of bounds");
        if (h.count && (h.reloc < header_end || !range(image_.size(), h.reloc, static_cast<uint64_t>(h.count) * 10)))
            return bad("relocation table out of bounds");
        uint32_t offset;
        if (!add_name(name, offset)) return false;
        const uint32_t index = obj_->add_section(offset, kind, align);
        Section& s = obj_->sections[index];
        s.size = h.size;
        if (kind != SectionKind::Bss && h.size)
            s.bytes.assign(image_.begin() + h.raw, image_.begin() + static_cast<size_t>(h.raw) + h.size);
    }
    return true;
}

bool Decoder::read_symbols()
{
    symbol_of_.assign(symcount_, 0);
    for (uint32_t i = 0; i < symcount_;)
    {
        const uint8_t* p = image_.data() + symptr_ + static_cast<size_t>(i) * 18;
        const uint8_t aux = p[17];
        if (static_cast<uint32_t>(aux) >= symcount_ - i) return bad("auxiliary symbols out of bounds");
        const uint32_t value = get32(p + 8);
        const uint16_t section = get16(p + 12);
        const uint16_t type = get16(p + 14);
        const uint8_t storage = p[16];
        // File records carry a filename in their auxiliary entries. They are
        // bookkeeping and cannot be used as relocation targets.
        if (storage == 103)
        {
            if (section != 0xfffe || !aux) return bad("invalid file symbol");
            i += 1u + aux;
            continue;
        }
        if (storage == 105) return bad("weak external symbols unsupported");
        if (storage != 2 && storage != 3) return bad("unsupported symbol storage class");
        if (section == 0 && value) return bad("common symbols unsupported");
        if (section != 0 && section != 0xffff && section > headers_.size())
            return bad("symbol section out of bounds");
        if (section == 0 && storage != 2) return bad("undefined static symbol");
        if (type != 0 && type != 0x20) return bad("unsupported symbol type");
        std::string name;
        if (!name_at(p, false, name)) return false;
        Symbol s;
        if (!add_name(name, s.name)) return false;
        s.binding = storage == 2 ? Binding::Global : Binding::Local;
        s.section = section == 0xffff ? kAbsoluteSection : section;
        s.value = value;
        s.type = type == 0x20 ? SymbolType::Function : SymbolType::None;
        // A section definition is a static symbol with the section name,
        // zero value, and one section-definition auxiliary record.
        if (storage == 3 && !type && !value && section && section != 0xffff &&
            name == section_names_[section - 1] && aux)
        {
            if (aux != 1) return bad("invalid section auxiliary count");
            const uint8_t* a = p + 18;
            const uint16_t section_number = get16(a + 12);
            const uint8_t selection = a[14];
            if (headers_[section - 1].flags & kComdat)
            {
                ComdatDefinition& d = comdats_[section];
                if (d.present) return bad("duplicate COMDAT section definition");
                if (selection != kSelectAny && selection != kSelectAssociative)
                    return bad("unsupported COMDAT selection " + std::to_string(selection));
                d.present = true;
                d.selection = selection;
                d.parent = section_number;
            }
            else
            {
                // Clang writes the section's own index in ordinary section-definition auxiliaries.
                if (selection || (section_number != 0 && section_number != section))
                    return bad("COMDAT or associative section symbol unsupported");
            }
            s.type = SymbolType::Section;
        }
        if (section && section != 0xffff && value > headers_[section - 1].size)
            return bad("symbol value outside section");
        const uint32_t index = obj_->add_symbol(s);
        symbol_of_[i] = index;
        if (storage == 2 && section && section != 0xffff && (headers_[section - 1].flags & kComdat))
        {
            ComdatDefinition& d = comdats_[section];
            // Only a zero-offset external definition can identify a root.
            if (!value)
            {
                if (d.leader) return bad("ambiguous COMDAT root leader");
                d.leader = index;
            }
        }
        i += 1u + aux;
    }
    return true;
}

bool Decoder::read_groups()
{
    const size_t count = headers_.size();
    // Resolve each COMDAT to its root. A visiting mark detects cycles even
    // when associations point forward or through other associative sections.
    std::vector<uint8_t> state(count + 1, 0);
    std::vector<uint32_t> root(count + 1, 0);
    for (uint32_t i = 1; i <= count; ++i)
    {
        if (!(headers_[i - 1].flags & kComdat)) continue;
        const ComdatDefinition& d = comdats_[i];
        if (!d.present) return bad("missing COMDAT section definition");
        if (d.selection == kSelectAny)
        {
            if (d.parent && d.parent != i) return bad("invalid COMDAT root section number");
            if (!d.leader) return bad("missing COMDAT root leader");
            root[i] = i;
            state[i] = 2;
        }
        else if (!d.parent || d.parent > count || !(headers_[d.parent - 1].flags & kComdat))
            return bad("missing COMDAT parent");
    }
    for (uint32_t i = 1; i <= count; ++i)
    {
        if (!(headers_[i - 1].flags & kComdat) || state[i] == 2) continue;
        std::vector<uint32_t> path;
        uint32_t current = i;
        while (state[current] != 2)
        {
            if (state[current] == 1) return bad("COMDAT association cycle");
            state[current] = 1;
            path.push_back(current);
            current = comdats_[current].parent;
        }
        const uint32_t resolved = root[current];
        for (uint32_t section : path)
        {
            root[section] = resolved;
            state[section] = 2;
        }
    }
    // Groups use decoded symbol indexes, not raw COFF symbol-table indexes.
    std::vector<uint32_t> group_of(count + 1, kNoGroup);
    for (uint32_t i = 1; i <= count; ++i)
    {
        if (!(headers_[i - 1].flags & kComdat) || root[i] != i) continue;
        const uint32_t group = static_cast<uint32_t>(obj_->groups.size());
        Group g;
        g.signature = comdats_[i].leader;
        g.sections.push_back(i);
        obj_->groups.push_back(std::move(g));
        group_of[i] = group;
        obj_->sections[i].group = group;
    }
    for (uint32_t i = 1; i <= count; ++i)
    {
        if (!(headers_[i - 1].flags & kComdat) || root[i] == i) continue;
        const uint32_t group = group_of[root[i]];
        obj_->groups[group].sections.push_back(i);
        obj_->sections[i].group = group;
    }
    return true;
}

bool Decoder::read_relocations()
{
    for (size_t i = 0; i < headers_.size(); ++i)
    {
        const SectionHeader& h = headers_[i];
        Section& s = obj_->sections[i + 1];
        std::vector<std::pair<uint64_t, uint64_t>> spans;
        for (uint32_t j = 0; j < h.count; ++j)
        {
            const uint8_t* p = image_.data() + h.reloc + static_cast<size_t>(j) * 10;
            const uint32_t offset = get32(p);
            const uint32_t sym = get32(p + 4);
            const uint16_t type = get16(p + 8);
            unsigned width;
            uint32_t model;
            if (type == 1) { width = 8; model = R_X86_64_64; }
            else if (type == 2) { width = 4; model = R_X86_64_32; }
            else if (type == 3) { width = 4; model = R_COFF_AMD64_ADDR32NB; }
            else if (type >= 4 && type <= 9) { width = 4; model = R_X86_64_PC32; }
            else return bad("unsupported relocation type " + std::to_string(type));
            if (sym >= symbol_of_.size() || !symbol_of_[sym]) return bad("invalid relocation symbol index");
            if (!range(s.bytes.size(), offset, width)) return bad("relocation field outside section data");
            const uint8_t* field = s.bytes.data() + offset;
            int64_t addend = width == 8 ? signed64(get64(field)) : signed32(get32(field));
            if (type >= 4 && type <= 9) addend -= 4 + (type - 4);
            s.relocations.push_back({offset, model, symbol_of_[sym], addend});
            spans.emplace_back(offset, static_cast<uint64_t>(offset) + width);
        }
        std::sort(spans.begin(), spans.end());
        for (size_t j = 1; j < spans.size(); ++j)
            if (spans[j].first < spans[j - 1].second) return bad("overlapping relocation fields");
    }
    return true;
}

} // namespace

bool is_coff_object(const std::vector<uint8_t>& image)
{
    if (image.size() < 20) return false;
    const uint8_t* p = image.data();
    // PE images have an optional header and/or the executable-image flag.
    return get16(p) == kAmd64 && get16(p + 16) == 0 && (get16(p + 18) & 0x2002u) == 0;
}

bool decode_coff_object(const std::vector<uint8_t>& image, ObjectFile& out, std::string& error)
{
    ObjectFile decoded;
    Decoder decoder(image, error);
    if (!decoder.decode(decoded)) return false;
    out = std::move(decoded);
    error.clear();
    return true;
}

bool read_coff_object(const std::string& path, ObjectFile& out, std::string& error)
{
    std::vector<uint8_t> image;
    const auto status=cxc::support::file_bytes::read(path.c_str(),image,std::numeric_limits<uint32_t>::max());
    if(status==cxc::support::file_bytes::Status::open_failed)return fail(error,"cannot open "+path);
    if(status==cxc::support::file_bytes::Status::size_failed)return fail(error,"unsupported file size for "+path);
    if(status!=cxc::support::file_bytes::Status::ok)return fail(error,"cannot read "+path);
    ObjectFile decoded;
    if (!decode_coff_object(image, decoded, error))
    {
        error = path + ": " + error;
        return false;
    }
    decoded.path = path;
    out = std::move(decoded);
    return true;
}

} // namespace object
} // namespace native
