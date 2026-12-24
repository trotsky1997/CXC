#include "../src/gpu_compile/native_archive_resolution.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

using namespace native::link;

namespace {

NativeSymbolMaterial symbol(std::uint32_t id, std::uint32_t name,
                            SymbolBinding binding, bool weak = false) {
    NativeSymbolMaterial s;
    s.symbol_id = id;
    s.name_id = name;
    s.binding = binding;
    s.weak_reference = weak;
    if (binding == SymbolBinding::strong || binding == SymbolBinding::weak) {
        s.location = NativeSymbolLocation::section;
        s.section_id = 1;
    }
    return s;
}

NativeObjectMaterial object(std::uint32_t id, std::uint32_t member,
                            std::vector<NativeSymbolMaterial> symbols) {
    NativeObjectMaterial o;
    o.object_id = id;
    o.member_id = member;
    o.section_ids = {1};
    o.symbols = std::move(symbols);
    return o;
}

const NativeSymbolResolution& resolution(const NativeArchivePlan& plan, std::uint32_t name) {
    for (const auto& r : plan.symbols.linked.resolutions)
        if (r.name_id == name) return r;
    assert(false && "missing resolution");
    return plan.symbols.linked.resolutions.at(0);
}

NativeLinkInput obj(std::size_t index) { return {NativeLinkInputKind::object, index}; }
NativeLinkInput lib(std::size_t index) { return {NativeLinkInputKind::archive, index}; }

void transitive_archive() {
    NativeArchiveInputs in;
    in.objects = {
        object(10, 0, {symbol(1, 100, SymbolBinding::undefined),
                       symbol(2, 900, SymbolBinding::undefined, true)}),
        object(11, 21, {symbol(1, 200, SymbolBinding::strong)}),
        object(12, 22, {symbol(1, 100, SymbolBinding::strong),
                        symbol(2, 200, SymbolBinding::undefined)}),
        object(13, 23, {symbol(1, 900, SymbolBinding::strong)}),
        object(14, 24, {symbol(1, 100, SymbolBinding::strong)})
    };
    in.archives = {{{1, 2, 3, 4}}};
    in.groups = {{NativeLinkGroupKind::sequence, {obj(0), lib(0)}}};
    auto p = plan_native_archive_resolution(in, RelocationDevice::cpu);
    assert(p);
    assert(p.objects.size() == 3 && p.extractions.size() == 2);
    assert(p.objects[0].object_id == 10 && !p.objects[0].archive_member);
    assert(p.objects[1].object_id == 12 && p.objects[1].extracted);
    assert(p.objects[2].object_id == 11 && p.objects[2].extracted);
    assert(p.extractions[0].trigger_name_id == 100);
    assert(p.extractions[1].trigger_name_id == 200);
    assert(p.extractions[0].member_position == 1 && p.extractions[1].member_position == 0);
    assert(resolution(p, 100).state == SymbolState::strong);
    assert(resolution(p, 200).state == SymbolState::strong);
    assert(resolution(p, 900).state == SymbolState::unresolved_weak);
    assert(resolution(p, 900).explicit_zero);
    assert(p.symbols.origins.size() == p.symbols.linked.candidates.size());
    assert(p.symbols.origins.at(static_cast<std::size_t>(resolution(p, 100).selected)).member_id == 22);
}

void ordering_and_groups() {
    NativeArchiveInputs in;
    in.objects = {
        object(1, 0, {symbol(1, 10, SymbolBinding::undefined)}),
        object(2, 2, {symbol(1, 20, SymbolBinding::strong)}),
        object(3, 3, {symbol(1, 10, SymbolBinding::strong),
                      symbol(2, 20, SymbolBinding::undefined)})
    };
    in.archives = {{{1}}, {{2}}};
    in.groups = {{NativeLinkGroupKind::sequence, {obj(0), lib(0), lib(1)}}};
    auto p = plan_native_archive_resolution(in, RelocationDevice::cpu);
    assert(p && p.extractions.size() == 1);
    assert(resolution(p, 20).state == SymbolState::unresolved_strong);
    in.groups[0].kind = NativeLinkGroupKind::rescan;
    p = plan_native_archive_resolution(in, RelocationDevice::cpu);
    assert(p && p.extractions.size() == 2);
    assert(p.extractions[0].archive_index == 1 && p.extractions[1].archive_index == 0);
    assert(resolution(p, 20).state == SymbolState::strong);
    in.groups = {{NativeLinkGroupKind::sequence, {lib(0), obj(0), lib(1), lib(0)}}};
    p = plan_native_archive_resolution(in, RelocationDevice::cpu);
    assert(p && p.extractions.size() == 2);
}

void weak_common_and_conflict() {
    auto common = symbol(1, 50, SymbolBinding::common);
    common.size = 16;
    common.alignment = 8;
    NativeArchiveInputs in;
    in.objects = {
        object(1, 0, {common, symbol(2, 60, SymbolBinding::undefined),
                      symbol(3, 70, SymbolBinding::weak)}),
        object(2, 2, {symbol(1, 50, SymbolBinding::weak)}),
        object(3, 3, {symbol(1, 50, SymbolBinding::strong)}),
        object(4, 4, {symbol(1, 60, SymbolBinding::weak)}),
        object(5, 5, {symbol(1, 70, SymbolBinding::strong)}),
        object(6, 0, {symbol(1, 50, SymbolBinding::strong)})
    };
    in.archives = {{{1, 2, 3, 4}}};
    in.groups = {{NativeLinkGroupKind::sequence, {obj(0), lib(0)}}};
    auto p = plan_native_archive_resolution(in, RelocationDevice::cpu);
    assert(p && p.extractions.size() == 2);
    assert(p.extractions[0].replaces_common && p.extractions[0].object_index == 2);
    assert(p.extractions[1].object_index == 3);
    assert(resolution(p, 50).state == SymbolState::strong);
    assert(resolution(p, 60).state == SymbolState::weak);
    assert(resolution(p, 70).state == SymbolState::weak);
    in.groups[0].inputs.push_back(obj(5));
    p = plan_native_archive_resolution(in, RelocationDevice::cpu);
    assert(p && resolution(p, 50).state == SymbolState::conflict);
}

void invalid_inputs() {
    NativeArchiveInputs in;
    in.objects = {object(1, 1, {symbol(1, 10, SymbolBinding::strong)})};
    in.archives = {{{0}}};
    in.groups = {{NativeLinkGroupKind::unsupported, {lib(0)}}};
    assert(!plan_native_archive_resolution(in, RelocationDevice::cpu));
    in.groups[0] = {NativeLinkGroupKind::sequence, {obj(0)}};
    assert(!plan_native_archive_resolution(in, RelocationDevice::cpu));
    in.groups[0].inputs = {lib(1)};
    assert(!plan_native_archive_resolution(in, RelocationDevice::cpu));
    in.groups[0].inputs = {lib(0)};
    in.archives[0].members.push_back(0);
    assert(!plan_native_archive_resolution(in, RelocationDevice::cpu));
    in.archives[0].members.pop_back();
    NativeSymbolBatchLimits limits;
    limits.symbols = 0;
    assert(!plan_native_archive_resolution(in, RelocationDevice::cpu, limits));
    in.objects[0].symbols[0].binding = SymbolBinding::common;
    in.objects[0].symbols[0].alignment = 3;
    assert(!plan_native_archive_resolution(in, RelocationDevice::cpu));
}

} // namespace

int main() {
    transitive_archive();
    ordering_and_groups();
    weak_common_and_conflict();
    invalid_inputs();
}
