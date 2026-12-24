#include "gpu_compile/lowir_local_alias_pairs.hpp"

#include <algorithm>
#include <cstdint>

namespace cxc { namespace gpu_compile {
namespace {

const LowirPointerOriginRow* find_row(const LowirPointerOrigins& origins,
                                      lowir::TempId temp) {
    const auto it = std::lower_bound(
        origins.rows.begin(), origins.rows.end(), temp,
        [](const LowirPointerOriginRow& row, lowir::TempId value) {
            return row.temp < value;
        });
    return it != origins.rows.end() && it->temp == temp ? &*it : nullptr;
}

bool exclusively_local(const LowirPointerOriginRow* row) {
    if (row == nullptr || row->unknown || row->origins.empty()) return false;
    for (const PointerOrigin& origin : row->origins) {
        if (origin.kind != PointerOriginKind::slot ||
            origin.id == lowir::kNoId) {
            return false;
        }
    }
    return true;
}

bool share_slot(const LowirPointerOriginRow& first,
                const LowirPointerOriginRow& second) {
    for (const PointerOrigin& a : first.origins) {
        for (const PointerOrigin& b : second.origins) {
            if (a.id == b.id) return true;
        }
    }
    return false;
}

} // namespace

LowirLocalAliasPairs analyze_lowir_local_alias_pairs(
    const LowirPointerOrigins& origins,
    const std::vector<LowirLocalAliasPairInput>& pairs,
    std::size_t maximum_pairs) {
    LowirLocalAliasPairs result;
    result.processed = std::min(pairs.size(), maximum_pairs);
    result.truncated = result.processed < pairs.size();
    result.rows.reserve(result.processed);

    for (std::size_t i = 0; i < result.processed; ++i) {
        const LowirLocalAliasPairInput& input = pairs[i];
        LowirLocalAliasPair row;
        row.first = input.first;
        row.second = input.second;

        const LowirPointerOriginRow* first = find_row(origins, input.first);
        const LowirPointerOriginRow* second = find_row(origins, input.second);
        if (exclusively_local(first) && exclusively_local(second)) {
            row.relation = share_slot(*first, *second)
                ? LowirLocalAliasRelation::may_alias
                : LowirLocalAliasRelation::disjoint;
        }
        result.rows.push_back(row);
    }
    return result;
}

} } // namespace cxc::gpu_compile
