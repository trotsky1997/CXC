#include "native/object/coff_archive_reader.h"
#include "native/object/coff_object.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace native::object;

namespace {

using Bytes = std::vector<uint8_t>;

void append(Bytes& bytes, const std::string& text)
{
    bytes.insert(bytes.end(), text.begin(), text.end());
}

void field(Bytes& bytes, const std::string& text, std::size_t width)
{
    assert(text.size() <= width);
    append(bytes, text);
    bytes.insert(bytes.end(), width - text.size(), ' ');
}

void put_u16(Bytes& bytes, std::size_t offset, uint16_t value)
{
    bytes[offset] = static_cast<uint8_t>(value);
    bytes[offset + 1] = static_cast<uint8_t>(value >> 8);
}

void put_u32(Bytes& bytes, std::size_t offset, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        bytes[offset + i] = static_cast<uint8_t>(value >> (8 * i));
}

Bytes archive_magic()
{
    Bytes bytes;
    append(bytes, "!<arch>\n");
    return bytes;
}

std::size_t add_member(Bytes& bytes, const std::string& name, const Bytes& data)
{
    const std::size_t offset = bytes.size();
    field(bytes, name, 16);
    field(bytes, "0", 12);
    field(bytes, "0", 6);
    field(bytes, "0", 6);
    field(bytes, "644", 8);
    field(bytes, std::to_string(data.size()), 10);
    append(bytes, "`\n");
    bytes.insert(bytes.end(), data.begin(), data.end());
    if (data.size() & 1) bytes.push_back('\n');
    return offset;
}

Bytes import_image(uint16_t machine, uint16_t ordinal_or_hint,
                   uint8_t import_type, uint8_t name_type,
                   const std::string& symbol, const std::string& dll,
                   const std::string& export_as = std::string())
{
    // Microsoft IMPORT_OBJECT_HEADER followed by its string payload.
    Bytes bytes(20, 0);
    put_u16(bytes, 2, 0xffff);
    put_u16(bytes, 6, machine);
    put_u32(bytes, 8, 0x12345678);
    put_u16(bytes, 16, ordinal_or_hint);
    put_u16(bytes, 18, static_cast<uint16_t>(import_type | (name_type << 2)));
    append(bytes, symbol);
    bytes.push_back(0);
    append(bytes, dll);
    bytes.push_back(0);
    if (name_type == 4)
    {
        append(bytes, export_as);
        bytes.push_back(0);
    }
    put_u32(bytes, 12, static_cast<uint32_t>(bytes.size() - 20));
    return bytes;
}

Bytes object_image()
{
    ObjectFile obj;
    const uint32_t section = obj.add_section(".text", SectionKind::Text, 16);
    obj.sections[section].bytes.push_back(0xc3);
    obj.sections[section].size = 1;
    Symbol symbol;
    symbol.name = obj.add_string("archive_function");
    symbol.binding = Binding::Global;
    symbol.type = SymbolType::Function;
    symbol.section = section;
    obj.add_symbol(symbol);
    Bytes image;
    std::string error;
    const bool ok = encode_coff_object(obj, image, error);
    assert(ok);
    return image;
}

CoffArchive decode(const Bytes& bytes)
{
    CoffArchive archive;
    std::string error;
    const bool ok = decode_coff_archive(bytes, archive, error);
    assert(ok && error.empty());
    return archive;
}

void check_unsupported(const Bytes& image)
{
    Bytes bytes = archive_magic();
    add_member(bytes, "bad.obj/", image);
    const CoffArchive archive = decode(bytes);
    assert(archive.members.size() == 1);
    const CoffArchiveMember& member = archive.members[0];
    assert(member.kind == CoffArchiveMemberKind::unsupported);
    assert(!member.short_import.has_value());
    assert(member.image == image);
}

void test_imports_and_ordinary_members()
{
    const Bytes named = import_image(0x8664, 0x1234, 0, 1, "Function", "sample.dll");
    const Bytes ordinal = import_image(0x014c, 0x4321, 1, 0, "_Data", "other.dll");
    const Bytes export_as = import_image(0xaa64, 7, 2, 4, "Local", "third.dll", "Remote");
    const Bytes ordinary = object_image();
    Bytes bytes = archive_magic();
    add_member(bytes, "/", {0, 0, 0, 0});
    const std::size_t named_offset = add_member(bytes, "named.obj/", named);
    const std::size_t ordinary_offset = add_member(bytes, "ordinary.obj/", ordinary);
    const std::size_t ordinal_offset = add_member(bytes, "ordinal.obj/", ordinal);
    const std::size_t export_offset = add_member(bytes, "export.obj/", export_as);
    add_member(bytes, "unknown/", {1, 2, 3});
    CoffArchive archive = decode(bytes);
    bytes.clear();
    assert(archive.members.size() == 5);
    const CoffArchiveMember& a = archive.members[0];
    assert(a.header_offset == named_offset && a.payload_offset == named_offset + 60);
    assert(a.kind == CoffArchiveMemberKind::short_import && a.image == named && a.short_import);
    const CoffShortImport& n = *a.short_import;
    assert(n.machine == 0x8664 && n.ordinal_or_hint == 0x1234);
    assert(n.import_type == 0 && n.name_type == 1);
    assert(n.symbol == "Function" && n.dll == "sample.dll" && n.export_as.empty());
    const CoffArchiveMember& b = archive.members[1];
    assert(b.header_offset == ordinary_offset && b.image == ordinary);
    assert(b.kind == CoffArchiveMemberKind::ordinary && !b.short_import);
    const CoffArchiveMember& c = archive.members[2];
    assert(c.header_offset == ordinal_offset && c.image == ordinal);
    assert(c.kind == CoffArchiveMemberKind::short_import && c.short_import);
    const CoffShortImport& o = *c.short_import;
    assert(o.machine == 0x014c && o.ordinal_or_hint == 0x4321);
    assert(o.import_type == 1 && o.name_type == 0);
    assert(o.symbol == "_Data" && o.dll == "other.dll" && o.export_as.empty());
    const CoffArchiveMember& d = archive.members[3];
    assert(d.header_offset == export_offset && d.image == export_as);
    assert(d.kind == CoffArchiveMemberKind::short_import && d.short_import);
    const CoffShortImport& e = *d.short_import;
    assert(e.machine == 0xaa64 && e.ordinal_or_hint == 7);
    assert(e.import_type == 2 && e.name_type == 4);
    assert(e.symbol == "Local" && e.dll == "third.dll" && e.export_as == "Remote");
    assert(archive.members[4].kind == CoffArchiveMemberKind::unsupported);
    assert(!archive.members[4].short_import);
}

void test_other_name_types()
{
    Bytes bytes = archive_magic();
    add_member(bytes, "noprefix.obj/", import_image(0x8664, 1, 0, 2, "_Foo", "a.dll"));
    add_member(bytes, "undecor.obj/", import_image(0x8664, 2, 0, 3, "_Foo@8", "a.dll"));
    const CoffArchive archive = decode(bytes);
    assert(archive.members.size() == 2);
    for (std::size_t i = 0; i < archive.members.size(); ++i)
    {
        const CoffArchiveMember& member = archive.members[i];
        assert(member.kind == CoffArchiveMemberKind::short_import && member.short_import);
        assert(member.short_import->name_type == i + 2);
        assert(member.short_import->export_as.empty());
    }
    // Preserve the original symbol spelling for the caller.
    assert(archive.members[0].short_import->symbol == "_Foo");
    assert(archive.members[1].short_import->symbol == "_Foo@8");
}

void test_malformed_imports()
{
    const Bytes valid = import_image(0x8664, 3, 0, 1, "Foo", "a.dll");
    Bytes bad = valid;
    bad.resize(4);
    check_unsupported(bad);
    bad = valid; bad.resize(19); check_unsupported(bad);
    bad = valid; put_u16(bad, 4, 1); check_unsupported(bad);
    bad = valid; put_u32(bad, 12, 0xffffffff); check_unsupported(bad);
    bad = valid; put_u32(bad, 12, 0); check_unsupported(bad);
    bad = valid; put_u16(bad, 18, 7); check_unsupported(bad); // reserved import type
    bad = valid; put_u16(bad, 18, 5 << 2); check_unsupported(bad); // reserved name type
    bad = valid; put_u16(bad, 18, 0x8004); check_unsupported(bad); // reserved bits
    bad = valid; bad.back() = 'x'; check_unsupported(bad); // missing DLL terminator
    bad = valid; bad[23] = 'x'; check_unsupported(bad); // missing symbol terminator
    check_unsupported(import_image(0x8664, 0, 0, 1, "", "a.dll"));
    check_unsupported(import_image(0x8664, 0, 0, 1, "Foo", ""));
    check_unsupported(import_image(0x8664, 0, 0, 4, "Foo", "a.dll", ""));
    bad = valid; put_u16(bad, 18, 4 << 2); check_unsupported(bad); // missing export-as
    bad = valid; bad.push_back(0); put_u32(bad, 12, static_cast<uint32_t>(bad.size() - 20));
    check_unsupported(bad); // unexpected third string
    bad = import_image(0x8664, 0, 0, 4, "Foo", "a.dll", "Bar");
    bad.pop_back(); put_u32(bad, 12, static_cast<uint32_t>(bad.size() - 20));
    check_unsupported(bad);
}

void test_extended_member_names()
{
    const Bytes imp = import_image(0x8664, 9, 0, 1, "Foo", "a.dll");
    Bytes bytes = archive_magic();
    Bytes names;
    append(names, "long_import_name.obj/\n");
    add_member(bytes, "//", names);
    add_member(bytes, "/0", imp);
    Bytes extended;
    append(extended, "extended.obj");
    const std::size_t length = extended.size();
    extended.insert(extended.end(), imp.begin(), imp.end());
    const std::size_t header = add_member(bytes, "#1/" + std::to_string(length), extended);
    const CoffArchive archive = decode(bytes);
    assert(archive.members.size() == 2);
    assert(archive.members[0].name == "long_import_name.obj");
    assert(archive.members[0].short_import && archive.members[0].short_import->symbol == "Foo");
    assert(archive.members[1].name == "extended.obj");
    assert(archive.members[1].header_offset == header);
    assert(archive.members[1].payload_offset == header + 60 + length);
    assert(archive.members[1].image == imp && archive.members[1].short_import);
}

} // namespace

int main(int argc, char** argv)
{
    test_imports_and_ordinary_members();
    test_other_name_types();
    test_malformed_imports();
    test_extended_member_names();
    if (argc == 2) {
        Bytes archive = archive_magic();
        add_member(archive, "helper.obj/", import_image(0x8664, 7, 0, 1, "helper", "helper.dll"));
        add_member(archive, "data.obj/", import_image(0x8664, 42, 1, 0, "data", "helper.dll"));
        std::ofstream out(std::filesystem::u8path(argv[1]), std::ios::binary);
        if (!out || !out.write(reinterpret_cast<const char*>(archive.data()), archive.size())) return 1;
    }
    return 0;
}
