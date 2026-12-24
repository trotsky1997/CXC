#include "../src/gpu_compile/coff_native_symbol_material.hpp"
#include "../src/native/object/coff_object.h"
#include <cassert>
#include <string>
#include <utility>
#include <vector>

using namespace native::object;
using namespace native::link;

static void add_named_symbol(ObjectFile& obj, const char* name, Binding binding,
                             std::uint32_t section)
{
    Symbol sym;
    sym.name = obj.add_string(std::string(name));
    sym.binding = binding;
    sym.type = SymbolType::Object;
    sym.section = section;
    sym.size = section == kUndefinedSection ? 0 : 4;
    obj.add_symbol(sym);
}

static ObjectFile round_trip(ObjectFile& source)
{
    std::vector<std::uint8_t> image;
    std::string error;
    const bool encoded = encode_coff_object(source, image, error);
    assert(encoded);
    ObjectFile decoded;
    const bool read = decode_coff_object(image, decoded, error);
    assert(read);
    return decoded;
}

int main()
{
    ObjectFile first;
    auto data1 = first.add_section(".data", SectionKind::Data, 4);
    first.sections[data1].bytes = {1, 0, 0, 0};
    first.sections[data1].size = 4;
    add_named_symbol(first, "shared", Binding::Global, kUndefinedSection);
    add_named_symbol(first, "missing", Binding::Global, kUndefinedSection);
    add_named_symbol(first, "private_name", Binding::Local, data1);

    ObjectFile second;
    auto data2 = second.add_section(".data", SectionKind::Data, 4);
    second.sections[data2].bytes = {2, 0, 0, 0};
    second.sections[data2].size = 4;
    add_named_symbol(second, "shared", Binding::Global, data2);
    add_named_symbol(second, "private_name", Binding::Local, data2);

    std::vector<ObjectFile> objects;
    objects.push_back(round_trip(first));
    objects.push_back(round_trip(second));
    auto result = resolve_coff_native_symbols(objects, RelocationDevice::cpu);
    assert(result);
    assert(result.objects.size() == 2);
    assert(result.names.size() == 3);
    assert(result.names[0].empty());
    assert(result.resolution.linked.resolutions.size() == 2);
    assert(result.resolution.origins.size() == 3);
    bool shared = false, missing = false;
    for (const auto& r : result.resolution.linked.resolutions) {
        assert(r.name_id < result.names.size());
        const auto& name = result.names[r.name_id];
        if (name == "shared") {
            shared = true;
            assert(r.state == SymbolState::strong);
            assert(r.selected < result.resolution.origins.size());
            const auto& origin = result.resolution.origins[r.selected];
            assert(origin.object_id == 1);
            const auto& sym = objects[1].symbols[origin.symbol_id];
            assert(std::string(objects[1].symbol_name(origin.symbol_id)) == "shared");
            assert(origin.location == NativeSymbolLocation::section);
            assert(origin.section_id == sym.section);
        } else if (name == "missing") {
            missing = true;
            assert(r.state == SymbolState::unresolved_strong);
            assert(r.selected == no_symbol_candidate);
        } else {
            assert(false);
        }
    }
    assert(shared && missing);
    for (const auto& origin : result.resolution.origins) {
        const auto& obj = objects[origin.object_id];
        assert(obj.symbols[origin.symbol_id].binding == Binding::Global);
    }

    NativeSymbolBatchLimits limits;
    limits.symbols = 2;
    auto limited = resolve_coff_native_symbols(objects, RelocationDevice::cpu, limits);
    assert(!limited && !limited.error.empty());

    ObjectFile unsupported;
    add_named_symbol(unsupported, "weak", Binding::Weak, kUndefinedSection);
    std::vector<ObjectFile> weak_objects;
    weak_objects.push_back(std::move(unsupported));
    auto weak = resolve_coff_native_symbols(weak_objects, RelocationDevice::cpu);
    assert(!weak && weak.error.find("weak") != std::string::npos);

    // Construct decoded groups directly so the test uses original indices.
    std::vector<ObjectFile> grouped;
    std::vector<std::uint32_t> leaders, associated;
    for (unsigned i = 0; i < 2; ++i) {
        ObjectFile obj;
        const auto code = obj.add_section(".text", SectionKind::Text, 4);
        const auto data = obj.add_section(".data", SectionKind::Data, 4);
        add_named_symbol(obj, "leader", Binding::Global, code);
        const auto leader = static_cast<std::uint32_t>(obj.symbols.size() - 1);
        add_named_symbol(obj, "associated", Binding::Global, data);
        auto& group = obj.groups.emplace_back();
        group.signature = leader;
        group.sections.push_back(code);
        group.sections.push_back(data);
        leaders.push_back(code);
        associated.push_back(data);
        grouped.push_back(std::move(obj));
    }
    auto selected = resolve_coff_native_symbols(grouped, RelocationDevice::cpu);
    assert(selected);
    assert(selected.discarded_sections.size() == 2);
    assert(!selected.discarded_sections[0][leaders[0]]);
    assert(!selected.discarded_sections[0][associated[0]]);
    assert(selected.discarded_sections[1][leaders[1]]);
    assert(selected.discarded_sections[1][associated[1]]);
    assert(selected.objects[1].section_ids.empty());
    assert(selected.objects[1].symbols.empty());
    assert(selected.resolution.origins.size() == 2);
    for (const auto& origin : selected.resolution.origins) {
        assert(origin.object_id == 0);
        assert(origin.symbol_id < grouped[0].symbols.size());
    }
    for (const auto& r : selected.resolution.linked.resolutions)
        assert(r.state == SymbolState::strong);

    auto unselected = resolve_coff_native_symbols(grouped, RelocationDevice::cpu, {}, false);
    assert(unselected);
    assert(!unselected.discarded_sections[1][leaders[1]]);
    assert(unselected.resolution.origins.size() == 4);
    // Without group selection, both definitions remain visible to resolution.
    for (const auto& r : unselected.resolution.linked.resolutions)
        assert(r.state != SymbolState::strong);

    // Ordinary definitions remain visible even when their names match.
    std::vector<ObjectFile> ordinary;
    for (unsigned i = 0; i < 2; ++i) {
        ObjectFile obj;
        const auto data = obj.add_section(".data", SectionKind::Data, 4);
        add_named_symbol(obj, "duplicate", Binding::Global, data);
        ordinary.push_back(std::move(obj));
    }
    auto conflict = resolve_coff_native_symbols(ordinary, RelocationDevice::cpu);
    assert(conflict);
    assert(conflict.resolution.origins.size() == 2);
    assert(conflict.resolution.linked.resolutions.size() == 1);
    assert(conflict.resolution.linked.resolutions[0].state != SymbolState::strong);
}
