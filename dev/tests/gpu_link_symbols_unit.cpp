#include "../src/gpu_compile/link_symbols.hpp"
#include <cassert>
#include <utility>

using namespace cxc::gpu_compile;

static LinkCandidate candidate(std::uint32_t name, LinkBinding binding,
        std::uint32_t symbol, bool weak_ref = false, std::uint64_t size = 0,
        std::uint64_t alignment = 1) {
    LinkCandidate c;
    c.name_id = name;
    c.object_id = symbol / 2;
    c.symbol_id = symbol;
    c.binding = binding;
    c.weak_reference = weak_ref;
    c.size = size;
    c.alignment = alignment;
    return c;
}

static void check_results(const std::vector<LinkResult>& r) {
    assert(r.size() == 7);
    assert(r[0].name_id == 10 && r[0].state == LinkState::strong && r[0].selected == 2);
    assert(r[1].name_id == 20 && r[1].state == LinkState::common && r[1].selected == 3);
    assert(r[1].common_size == 64 && r[1].common_alignment == 32);
    assert(r[2].name_id == 30 && r[2].state == LinkState::conflict);
    assert(r[2].selected == 5 && r[2].conflicting == 7);
    assert(r[3].name_id == 40 && r[3].state == LinkState::unresolved_weak);
    assert(r[3].explicit_zero && r[3].selected == no_link_candidate);
    assert(r[4].name_id == 50 && r[4].state == LinkState::unresolved_strong);
    assert(!r[4].explicit_zero && r[4].selected == no_link_candidate);
    assert(r[5].name_id == 60 && r[5].state == LinkState::weak && r[5].selected == 12);
    assert(r[6].name_id == 70 && r[6].state == LinkState::unresolved_strong);
    assert(!r[6].explicit_zero);
}

int main() {
    using B = LinkBinding;
    std::vector<LinkCandidate> input = {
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
    auto cpu = link_symbols_cpu(input);
    assert(cpu && cpu.used == Device::cpu);
    check_results(cpu.value);
    auto stage = link_symbols(input, Device::cpu);
    assert(stage && stage.used == Device::cpu && stage.value.candidates.size() == input.size());
    check_results(stage.value.results);
    auto automatic = link_symbols(input);
    assert(automatic);
    check_results(automatic.value.results);
    auto empty = link_symbols({}, Device::cpu);
    assert(empty && empty.value.results.empty());
    input.push_back(candidate(80, B::common, 16, false, 1, 3));
    auto invalid = link_symbols(std::move(input), Device::cpu);
    assert(!invalid && invalid.value.results.empty());
}
