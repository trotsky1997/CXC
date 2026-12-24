#include "gpu_compile/lowir_local_alias_pairs.hpp"

#include <cassert>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

LowirPointerOriginRow row(lowir::TempId temp,
                          std::initializer_list<PointerOrigin> origins,
                          bool unknown = false) {
    LowirPointerOriginRow result;
    result.temp = temp;
    result.unknown = unknown;
    result.origins.assign(origins.begin(), origins.end());
    return result;
}

} // namespace

// Source-only unit entry point; it uses only the public analysis interface.
void lowir_local_alias_pairs_unit() {
    LowirPointerOrigins origins;
    origins.rows = {
        row(0, {{PointerOriginKind::slot, 10}}),
        row(1, {{PointerOriginKind::slot, 11}}),
        row(2, {{PointerOriginKind::slot, 10}, {PointerOriginKind::slot, 12}}),
        row(3, {{PointerOriginKind::global, 20}}),
        row(4, {{PointerOriginKind::nullable, lowir::kNoId}}),
        row(5, {{PointerOriginKind::slot, 13}}, true),
        row(6, {})
    };

    const std::vector<LowirLocalAliasPairInput> queries = {
        {0, 0}, {0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {0, 6}, {0, 99}
    };
    const LowirLocalAliasPairs all =
        analyze_lowir_local_alias_pairs(origins, queries, queries.size());
    assert(!all.truncated);
    assert(all.processed == queries.size());
    assert(all.rows.size() == queries.size());
    assert(all.rows[0].relation == LowirLocalAliasRelation::may_alias);
    assert(all.rows[1].relation == LowirLocalAliasRelation::disjoint);
    assert(all.rows[2].relation == LowirLocalAliasRelation::may_alias);
    assert(all.rows[3].relation == LowirLocalAliasRelation::unknown);
    assert(all.rows[4].relation == LowirLocalAliasRelation::unknown);
    assert(all.rows[5].relation == LowirLocalAliasRelation::unknown);
    assert(all.rows[6].relation == LowirLocalAliasRelation::unknown);
    assert(all.rows[7].relation == LowirLocalAliasRelation::unknown);

    const LowirLocalAliasPairs bounded =
        analyze_lowir_local_alias_pairs(origins, queries, 2);
    assert(bounded.truncated);
    assert(bounded.processed == 2);
    assert(bounded.rows.size() == 2);
    assert(bounded.rows[0].first == 0 && bounded.rows[0].second == 0);
    assert(bounded.rows[1].first == 0 && bounded.rows[1].second == 1);

    const LowirLocalAliasPairs empty_limit =
        analyze_lowir_local_alias_pairs(origins, queries, 0);
    assert(empty_limit.truncated);
    assert(empty_limit.processed == 0);
    assert(empty_limit.rows.empty());
}

} } // namespace cxc::gpu_compile
