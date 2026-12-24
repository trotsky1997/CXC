#include "../src/gpu_compile/coff_native_archive_link_plan.hpp"
#include "../src/native/object/coff_object.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <cstdint>
#include <string>
#include <vector>

using namespace native::object;
using namespace native::link;

namespace {

void add_symbol(ObjectFile& obj, const char* name, std::uint32_t section,
                Binding binding = Binding::Global)
{
    Symbol sym;
    sym.name = obj.add_string(std::string(name));
    sym.binding = binding;
    sym.type = SymbolType::Object;
    sym.section = section;
    sym.size = section == kUndefinedSection ? 0 : 4;
    obj.add_symbol(sym);
}

std::vector<std::uint8_t> make_object(const char* defined, const char* referenced = nullptr)
{
    ObjectFile obj;
    const auto section = obj.add_section(".data", SectionKind::Data, 4);
    obj.sections[section].bytes = {1, 0, 0, 0};
    obj.sections[section].size = 4;
    if (defined) add_symbol(obj, defined, section);
    if (referenced) add_symbol(obj, referenced, kUndefinedSection);
    add_symbol(obj, "private_name", section, Binding::Local);
    std::vector<std::uint8_t> image;
    std::string error;
    const bool ok = encode_coff_object(obj, image, error);
    assert(ok);
    return image;
}

void append_text(std::vector<std::uint8_t>& out, const std::string& text)
{
    out.insert(out.end(), text.begin(), text.end());
}

std::string field(std::string value, std::size_t width)
{
    assert(value.size() <= width);
    value.resize(width, ' ');
    return value;
}

void append_member(std::vector<std::uint8_t>& archive, const std::string& name,
                   const std::vector<std::uint8_t>& image)
{
    append_text(archive, field(name + "/", 16) + field("0", 12) +
        field("0", 6) + field("0", 6) + field("100644", 8) +
        field(std::to_string(image.size()), 10) + "`\n");
    archive.insert(archive.end(), image.begin(), image.end());
    if (image.size() % 2) archive.push_back('\n');
}

std::vector<std::uint8_t> make_archive()
{
    std::vector<std::uint8_t> archive;
    append_text(archive, "!<arch>\n");
    append_member(archive, "needed.obj", make_object("needed", "second"));
    append_member(archive, "unused.obj", make_object("unused"));
    append_member(archive, "second.obj", make_object("second"));
    return archive;
}

bool has_state(const CoffArchiveLinkResult& result, const std::string& name,
               SymbolState state)
{
    for (const auto& resolution : result.plan.symbols.linked.resolutions) {
        assert(resolution.name_id < result.names.size());
        if (result.names[resolution.name_id] == name && resolution.state == state)
            return true;
    }
    return false;
}

void check_selected(const CoffArchiveLinkResult& result,
                    const std::vector<ObjectFile>& selected,
                    const std::vector<std::string>& paths)
{
    assert(result);
    assert(selected.size() == paths.size());
    assert(selected.size() == result.plan.objects.size());
    for (std::size_t i = 0; i < selected.size(); ++i) {
        const auto id = result.plan.objects[i].object_id;
        assert(id < result.object_labels.size());
        assert(selected[i].path == result.object_labels[id]);
        assert(selected[i].path == paths[i]);
        assert(!selected[i].sections.empty());
    }
}

} // namespace

int main(int argc,char** argv)
{
    CoffArchiveLinkInput root;
    root.kind = CoffArchiveLinkInputKind::object;
    root.label = "root.obj";
    root.image = make_object("entry", "needed");
    CoffArchiveLinkInput lib;
    lib.kind = CoffArchiveLinkInputKind::archive;
    lib.label = "library.lib";
    lib.image = make_archive();

    auto result = plan_coff_archive_link({root, lib}, false, RelocationDevice::cpu);
    if(!result)std::fprintf(stderr,"%s\n",result.error.c_str());
    assert(result);
    assert(result.object_labels.size() == 4);
    assert(result.plan.objects.size() == 3);
    assert(result.plan.extractions.size() == 2);
    const auto& first = result.plan.extractions[0];
    const auto& second = result.plan.extractions[1];
    assert(first.archive_index == 0 && first.member_position == 0);
    assert(second.archive_index == 0 && second.member_position == 2);
    assert(result.object_labels[first.object_index] == "library.lib(needed.obj)");
    assert(result.object_labels[second.object_index] == "library.lib(second.obj)");
    assert(has_state(result, "needed", SymbolState::strong));
    assert(has_state(result, "second", SymbolState::strong));
    for (const auto& object : result.plan.objects)
        assert(result.object_labels[object.object_id] != "library.lib(unused.obj)");

    std::vector<ObjectFile> selected;
    auto extracted = plan_coff_archive_link({root, lib}, false, RelocationDevice::cpu, {}, &selected);
    check_selected(extracted, selected, {"root.obj", "library.lib(needed.obj)", "library.lib(second.obj)"});
    assert(extracted.names == result.names);
    assert(extracted.object_labels == result.object_labels);

    // A preceding archive is revisited when the whole sequence is a group.
    auto sequence = plan_coff_archive_link({lib, root}, false, RelocationDevice::cpu, {}, &selected);
    check_selected(sequence, selected, {"root.obj"});
    assert(sequence.plan.extractions.empty());
    assert(has_state(sequence, "needed", SymbolState::unresolved_strong));
    auto rescanned = plan_coff_archive_link({lib, root}, true, RelocationDevice::cpu, {}, &selected);
    check_selected(rescanned, selected, {"root.obj", "library.lib(needed.obj)", "library.lib(second.obj)"});
    assert(rescanned.plan.extractions.size() == 2);
    assert(has_state(rescanned, "second", SymbolState::strong));

    // Short import objects must be reported even when unreferenced.
    CoffArchiveLinkInput imports;
    imports.kind = CoffArchiveLinkInputKind::archive;
    imports.label = "imports.lib";
    append_text(imports.image, "!<arch>\n");
    std::vector<std::uint8_t> short_import = {
        0, 0, 0xff, 0xff, 0, 0, 0x64, 0x86,
        0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0,
        'f', 'o', 'o', 0, 'd', 'l', 'l', 0
    };
    append_member(imports.image, "import.obj", short_import);
    auto rejected = plan_coff_archive_link({root, imports}, false, RelocationDevice::cpu);
    assert(!rejected);
    assert(rejected.error.find("imports.lib(import.obj)") != std::string::npos);
    assert(rejected.error.find("unavailable") != std::string::npos);

    // Failure after decoding a direct object leaves the previous output intact.
    CoffArchiveLinkInput malformed = lib;
    malformed.image.resize(10);
    const auto previous_section = selected[0].sections[0].bytes;
    auto invalid = plan_coff_archive_link({root, malformed}, false, RelocationDevice::cpu, {}, &selected);
    assert(!invalid && !invalid.error.empty());
    assert(selected.size() == 3);
    assert(selected[0].path == "root.obj");
    assert(selected[0].sections[0].bytes == previous_section);
    assert(selected[1].path == "library.lib(needed.obj)");
    assert(selected[2].path == "library.lib(second.obj)");

    NativeSymbolBatchLimits limits;
    limits.objects = 2;
    auto limited = plan_coff_archive_link({root, lib}, false, RelocationDevice::cpu, limits, &selected);
    assert(!limited && !limited.error.empty());
    assert(selected.size() == 3);
    assert(selected[0].path == "root.obj");
    assert(selected[1].path == "library.lib(needed.obj)");
    assert(selected[2].path == "library.lib(second.obj)");

    if(argc==2) {
        const auto directory=std::filesystem::u8path(argv[1]);
        const auto save=[&](const char* name,const std::vector<std::uint8_t>& bytes){
            std::ofstream out(directory/name,std::ios::binary|std::ios::trunc);
            out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            out.close();
            assert(out);
        };
        save("root.obj",root.image);
        save("library.lib",lib.image);
        save("needed.obj",make_object("needed","second"));
        save("second.obj",make_object("second"));
    } else assert(argc==1);
}
