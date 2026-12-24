#include "../src/gpu_compile/native_cross_object_symbol_batches.hpp"
#include <cassert>

using namespace native::link;

static NativeSymbolMaterial definition(std::uint32_t id, std::uint32_t name,
                                       SymbolBinding binding, std::uint32_t section)
{
    NativeSymbolMaterial s;
    s.symbol_id = id;
    s.name_id = name;
    s.binding = binding;
    s.location = NativeSymbolLocation::section;
    s.section_id = section;
    return s;
}

int main()
{
    NativeObjectMaterial first;
    first.object_id = 17;
    first.section_ids = {41};
    first.symbols.push_back(definition(8, 100, SymbolBinding::weak, 41));
    first.symbols.push_back(definition(9, 101, SymbolBinding::strong, 41));
    NativeSymbolMaterial common;
    common.symbol_id = 10;
    common.name_id = 102;
    common.binding = SymbolBinding::common;
    common.size = 24;
    common.alignment = 8;
    first.symbols.push_back(common);
    NativeSymbolMaterial weak_ref;
    weak_ref.symbol_id = 11;
    weak_ref.name_id = 103;
    weak_ref.weak_reference = true;
    first.symbols.push_back(weak_ref);

    NativeObjectMaterial second;
    second.object_id = 29;
    second.section_ids = {73};
    second.symbols.push_back(definition(3, 100, SymbolBinding::weak, 73));
    second.symbols.push_back(definition(4, 101, SymbolBinding::strong, 73));
    common.symbol_id = 5;
    common.size = 48;
    common.alignment = 16;
    second.symbols.push_back(common);
    NativeSymbolMaterial unresolved;
    unresolved.symbol_id = 6;
    unresolved.name_id = 104;
    second.symbols.push_back(unresolved);

    auto result = resolve_native_cross_object_symbols({first, second}, RelocationDevice::cpu);
    assert(result);
    assert(result.linked.candidates.size() == 8 && result.origins.size() == 8);
    const auto& r = result.linked.resolutions;
    assert(r.size() == 5);
    // Two weak definitions select the first in input order.
    assert(r[0].name_id == 100 && r[0].state == SymbolState::weak);
    assert(r[0].selected == 0 && r[0].conflicting == no_symbol_candidate);
    assert(result.origins[r[0].selected].object_id == 17);
    assert(result.origins[r[0].selected].symbol_id == 8);
    assert(result.origins[r[0].selected].section_id == 41);
    assert(r[1].state == SymbolState::conflict);
    assert(result.origins[r[1].selected].object_id == 17);
    assert(result.origins[r[1].conflicting].object_id == 29);
    assert(result.origins[r[1].conflicting].section_id == 73);
    assert(r[2].state == SymbolState::common && r[2].common_size == 48);
    assert(r[2].common_alignment == 16);
    assert(r[3].state == SymbolState::unresolved_weak && r[3].explicit_zero);
    assert(r[3].selected == no_symbol_candidate);
    assert(r[4].state == SymbolState::unresolved_strong && !r[4].explicit_zero);
    assert(r[4].selected == no_symbol_candidate);

    // Strong definitions override weak definitions. Unextracted archive
    // members contribute no definitions or references.
    second.symbols[0].binding = SymbolBinding::strong;
    second.archive_member = true;
    second.member_id = 90;
    auto dormant = resolve_native_cross_object_symbols({first, second}, RelocationDevice::cpu);
    assert(dormant && dormant.origins.size() == 4);
    second.extracted = true;
    auto extracted = resolve_native_cross_object_symbols({first, second}, RelocationDevice::cpu);
    assert(extracted && extracted.linked.resolutions[0].state == SymbolState::strong);
    auto selected = extracted.linked.resolutions[0].selected;
    assert(extracted.origins[selected].archive_member && extracted.origins[selected].member_id == 90);
    assert(extracted.origins[selected].symbol_id == 3);

    second.symbols[0].section_id = 999;
    assert(!resolve_native_cross_object_symbols({first, second}, RelocationDevice::cpu));
    NativeSymbolBatchLimits limits;
    limits.symbols = 7;
    assert(!resolve_native_cross_object_symbols({first, second}, RelocationDevice::cpu, limits));
    assert(!resolve_native_cross_object_symbols({first, first}, RelocationDevice::cpu));
    auto empty = resolve_native_cross_object_symbols({}, RelocationDevice::cpu);
    assert(empty && empty.origins.empty() && empty.linked.resolutions.empty());
}
