#include "native/object/coff_archive_reader.h"
#include "native/object/coff_object.h"

#include <cassert>
#include <cstddef>
#include <string>
#include <vector>

using namespace native::object;

namespace {

void append(std::vector<uint8_t>& bytes, const std::string& text)
{
    bytes.insert(bytes.end(), text.begin(), text.end());
}

void field(std::vector<uint8_t>& bytes, const std::string& text, std::size_t width)
{
    assert(text.size() <= width);
    append(bytes, text);
    bytes.insert(bytes.end(), width - text.size(), ' ');
}

std::vector<uint8_t> archive_magic()
{
    std::vector<uint8_t> bytes;
    append(bytes, "!<arch>\n");
    return bytes;
}

std::size_t add_member(std::vector<uint8_t>& bytes, const std::string& name,
                       const std::vector<uint8_t>& data)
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

std::vector<uint8_t> object_image()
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
    std::vector<uint8_t> image;
    std::string error;
    const bool ok = encode_coff_object(obj, image, error);
    assert(ok);
    return image;
}

std::vector<uint8_t> import_image()
{
    // A short import header followed by the symbol and DLL names.
    const std::vector<uint8_t> names = {'f', 'o', 'o', 0, 'x', '.', 'd', 'l', 'l', 0};
    std::vector<uint8_t> image = {0, 0, 0xff, 0xff, 0, 0, 0x64, 0x86,
                                  0, 0, 0, 0, 10, 0, 0, 0, 0, 0, 4, 0};
    image.insert(image.end(), names.begin(), names.end());
    return image;
}

void rejected(const std::vector<uint8_t>& bytes)
{
    CoffArchive out;
    CoffArchiveMember sentinel;
    sentinel.name = "unchanged";
    sentinel.image = {42};
    out.members.push_back(sentinel);
    std::string error;
    const bool ok = decode_coff_archive(bytes, out, error);
    assert(!ok && !error.empty());
    assert(out.members.size() == 1 && out.members[0].name == "unchanged");
    assert(out.members[0].image == sentinel.image);
}

void test_members(bool nul_names)
{
    const std::vector<uint8_t> obj = object_image();
    const std::vector<uint8_t> imp = import_image();
    std::vector<uint8_t> bytes = archive_magic();
    // Empty linker directories, in both standard directory formats.
    add_member(bytes, "/", {0, 0, 0, 0});
    add_member(bytes, "/", {0, 0, 0, 0, 0, 0, 0, 0});
    add_member(bytes, "/SYM64/", {0, 0, 0, 0, 0, 0, 0, 0});
    const std::string long_name = "directory/long_object_name.obj";
    const std::string second_name = "another_long_name.obj";
    std::vector<uint8_t> names;
    append(names, long_name);
    if (nul_names) names.push_back(0); else append(names, "/\n");
    const std::size_t second = names.size();
    append(names, second_name);
    if (nul_names) names.push_back(0); else append(names, "/\n");
    add_member(bytes, "//", names);
    const std::size_t a = add_member(bytes, "short.obj/", obj);
    const std::size_t b = add_member(bytes, "/0", obj);
    const std::size_t c = add_member(bytes, "/" + std::to_string(second), imp);
    const std::size_t d = add_member(bytes, "other/", {1, 2, 3});
    CoffArchive out;
    std::string error = "old error";
    const bool ok = decode_coff_archive(bytes, out, error);
    assert(ok && error.empty() && out.members.size() == 4);
    assert(out.members[0].name == "short.obj" && out.members[0].header_offset == a);
    assert(out.members[1].name == long_name && out.members[1].header_offset == b);
    assert(out.members[2].name == second_name && out.members[2].header_offset == c);
    assert(out.members[3].name == "other" && out.members[3].header_offset == d);
    for (const CoffArchiveMember& member : out.members)
        assert(member.payload_offset == member.header_offset + 60);
    assert(out.members[0].kind == CoffArchiveMemberKind::ordinary && out.members[0].image == obj);
    assert(out.members[1].kind == CoffArchiveMemberKind::ordinary && out.members[1].image == obj);
    assert(out.members[2].kind == CoffArchiveMemberKind::short_import && out.members[2].image == imp);
    assert(out.members[3].kind == CoffArchiveMemberKind::unsupported);
    bytes.clear();
    assert(out.members[0].image == obj && out.members[2].image == imp);
}

void test_extended_name()
{
    std::vector<uint8_t> bytes = archive_magic();
    std::vector<uint8_t> data;
    append(data, "long name.obj");
    const std::size_t length = data.size();
    const std::vector<uint8_t> obj = object_image();
    data.insert(data.end(), obj.begin(), obj.end());
    const std::size_t header = add_member(bytes, "#1/" + std::to_string(length), data);
    CoffArchive out;
    std::string error;
    const bool ok = decode_coff_archive(bytes, out, error);
    assert(ok && out.members.size() == 1);
    assert(out.members[0].name == "long name.obj");
    assert(out.members[0].header_offset == header);
    assert(out.members[0].payload_offset == header + 60 + length);
    assert(out.members[0].image == obj && out.members[0].kind == CoffArchiveMemberKind::ordinary);
}

void test_bad_archives()
{
    rejected({});
    std::vector<uint8_t> bytes;
    append(bytes, "!<thin>\n");
    rejected(bytes);
    const std::vector<uint8_t> empty = archive_magic();
    CoffArchive out;
    std::string error;
    const bool ok = decode_coff_archive(empty, out, error);
    assert(ok && out.members.empty());
    bytes = empty;
    add_member(bytes, "x/", {1, 2, 3});
    std::vector<uint8_t> bad = bytes;
    bad[8 + 58] = 'x'; rejected(bad);
    bad = bytes; bad[8 + 48] = 'x'; rejected(bad);
    bad = bytes; bad[8 + 49] = '1'; rejected(bad);
    bad = bytes; bad.pop_back(); rejected(bad);
    bad = bytes; bad.back() = 0; rejected(bad);
    bad = bytes; bad.resize(8 + 59); rejected(bad);
    bad = bytes; bad.resize(8 + 61); rejected(bad);
    bad = empty; add_member(bad, "/0", {}); rejected(bad);
    bad = empty; add_member(bad, "//", {'a', '/', '\n'});
    add_member(bad, "/1", {}); rejected(bad);
    bad = empty; add_member(bad, "//", {'a', '/', '\n'});
    add_member(bad, "/3", {}); rejected(bad);
    bad = empty; add_member(bad, "//", {'a', 'b'});
    add_member(bad, "/0", {}); rejected(bad);
    bad = empty; add_member(bad, "//", {}); add_member(bad, "//", {}); rejected(bad);
    bad = empty; add_member(bad, "#1/8", {'a'}); rejected(bad);
    bad = empty; add_member(bad, "/bad", {}); rejected(bad);
}

void test_table_after_reference_and_unsupported()
{
    std::vector<uint8_t> bytes = archive_magic();
    add_member(bytes, "/0", {0, 0, 0xff, 0xff, 2, 0, 0x64, 0x86,
                              0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    add_member(bytes, "//", {'n', 'a', 'm', 'e', '/', '\n'});
    CoffArchive out;
    std::string error;
    const bool ok = decode_coff_archive(bytes, out, error);
    assert(ok && out.members.size() == 1);
    assert(out.members[0].name == "name");
    assert(out.members[0].kind == CoffArchiveMemberKind::unsupported);
}

} // namespace

int main()
{
    test_members(false);
    test_members(true);
    test_extended_name();
    test_bad_archives();
    test_table_after_reference_and_unsupported();
    return 0;
}
