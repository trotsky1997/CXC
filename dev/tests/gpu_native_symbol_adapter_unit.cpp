#include "../src/native/link/gpu_symbols.h"
#include "../src/gpu_compile/link_symbols.hpp"

#include <cassert>

using namespace native::link;

static ResolvedSymbolCandidate candidate(std::uint32_t name, SymbolBinding binding,
    std::uint32_t symbol, bool weak_ref = false, std::uint64_t size = 0,
    std::uint64_t alignment = 1)
{
    ResolvedSymbolCandidate c;
    c.name_id = name;
    c.object_id = symbol / 2;
    c.symbol_id = symbol;
    c.binding = binding;
    c.weak_reference = weak_ref;
    c.size = size;
    c.alignment = alignment;
    return c;
}

static void check_results(const NativeSymbolResult& result)
{
    using S = SymbolState;
    assert(result && result.candidates.size() == 16);
    const auto& r = result.resolutions;
    assert(r.size() == 7);
    assert(r[0].name_id == 10 && r[0].state == S::strong && r[0].selected == 2);
    assert(result.candidates[r[0].selected].symbol_id == 2);
    assert(result.candidates[r[0].selected].object_id == 1);
    assert(r[1].name_id == 20 && r[1].state == S::common && r[1].selected == 3);
    assert(r[1].common_size == 64 && r[1].common_alignment == 32);
    assert(r[2].name_id == 30 && r[2].state == S::conflict);
    assert(r[2].selected == 5 && r[2].conflicting == 7);
    assert(r[3].name_id == 40 && r[3].state == S::unresolved_weak);
    assert(r[3].explicit_zero && r[3].selected == no_symbol_candidate);
    assert(r[4].name_id == 50 && r[4].state == S::unresolved_strong);
    assert(!r[4].explicit_zero && r[4].selected == no_symbol_candidate);
    assert(r[5].name_id == 60 && r[5].state == S::weak && r[5].selected == 12);
    assert(r[6].name_id == 70 && r[6].state == S::unresolved_strong);
    assert(!r[6].explicit_zero && r[6].selected == no_symbol_candidate);
    for (std::size_t i = 0; i < r.size(); ++i)
        if (i != 2) assert(r[i].conflicting == no_symbol_candidate);
}

int main()
{
    using B = SymbolBinding;
    std::vector<ResolvedSymbolCandidate> input = {
        candidate(10, B::weak, 0),
        candidate(10, B::common, 1, false, 8, 8),
        candidate(10, B::strong, 2),
        candidate(20, B::common, 3, false, 64, 8),
        candidate(20, B::common, 4, false, 16, 32),
        candidate(30, B::strong, 5),
        candidate(40, B::undefined, 6, true),
        candidate(30, B::strong, 7),
        candidate(50, B::undefined, 8),
        candidate(30, B::strong, 9),
        candidate(40, B::undefined, 10, true),
        candidate(20, B::weak, 11),
        candidate(60, B::weak, 12),
        candidate(60, B::weak, 13),
        candidate(70, B::undefined, 14, true),
        candidate(70, B::undefined, 15)
    };
    auto cpu = resolve_native_symbols(input, RelocationDevice::cpu);
    assert(cpu && cpu.used == RelocationDevice::cpu);
    check_results(cpu);
    auto automatic = resolve_native_symbols(input);
    check_results(automatic);

    auto empty = resolve_native_symbols({}, RelocationDevice::cpu);
    assert(empty && empty.candidates.empty() && empty.resolutions.empty());

    if (!::cxc::gpu_compile::link_cuda_built()) {
        auto gpu = resolve_native_symbols(input, RelocationDevice::gpu);
        assert(!gpu && !gpu.error.empty() && gpu.used == RelocationDevice::gpu);
        assert(gpu.candidates.empty() && gpu.resolutions.empty());
    }

    input.push_back(candidate(80, B::common, 16, false, 1, 3));
    auto invalid = resolve_native_symbols(input, RelocationDevice::cpu);
    assert(!invalid && !invalid.error.empty() && invalid.resolutions.empty());
    input.back().binding = static_cast<B>(255);
    auto invalid_binding = resolve_native_symbols(input);
    assert(!invalid_binding && invalid_binding.resolutions.empty());
    auto invalid_device = resolve_native_symbols({}, static_cast<RelocationDevice>(255));
    assert(!invalid_device && invalid_device.resolutions.empty());
}
