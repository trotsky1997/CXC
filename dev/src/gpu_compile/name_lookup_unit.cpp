#include "name_lookup.hpp"
#include <cassert>
#include <vector>

using namespace cxc::gpu_compile;

int main() {
    const std::vector<std::uint32_t> parents{1, 2, lookup_root};
    const std::vector<SymbolRow> rows{{7, 2, 70}, {7, 0, 10}, {8, 1, 81}, {8, 1, 82}};
    const std::vector<LookupQuery> qs{{7, 0}, {8, 0}, {9, 1}};
    auto got = lookup_cpu(rows, parents, qs);
    assert(got && got.value.size() == 3);
    assert(got.value[0].found && got.value[0].symbol_id == 10); // nearest shadow
    assert(got.value[1].found && got.value[1].ambiguous && got.value[1].state == LookupState::ambiguous);
    assert(!got.value[2].found && got.value[2].state == LookupState::missing);

    auto bad_scope = lookup_cpu(rows, parents, {{7, 3}});
    assert(!bad_scope && bad_scope.error == "lookup scope is out of range");
    auto bad_parent = lookup_cpu({}, {4}, {{1, 0}});
    assert(!bad_parent && bad_parent.error == "scope parent is out of range");
    auto cycle = lookup_cpu({}, {1, 0}, {{1, 0}});
    assert(!cycle && cycle.error == "scope parent cycle detected");
    return 0;
}
