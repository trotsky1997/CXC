#pragma once
#include "stages.hpp"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#if defined(__CUDACC__)
#define CXC_LOOKUP_HD __host__ __device__
#else
#define CXC_LOOKUP_HD
#endif

namespace cxc { namespace gpu_compile {

constexpr std::uint32_t lookup_root = std::numeric_limits<std::uint32_t>::max();

struct SymbolRow { std::uint32_t name_id, scope_id, symbol_id; };
struct LookupQuery { std::uint32_t name_id, scope_id; };
enum class LookupState : std::uint8_t { missing, found, ambiguous, invalid_scope, invalid_parent, cycle };
struct LookupResult {
    std::uint32_t symbol_id = 0;
    LookupState state = LookupState::missing;
    bool found = false;
    bool ambiguous = false;
};

// Shared bounded lexical walk. A root scope has parent == lookup_root.
CXC_LOOKUP_HD inline LookupResult lookup_one(const SymbolRow* rows, std::size_t row_count,
        const std::uint32_t* parents, std::size_t scope_count, LookupQuery q) noexcept {
    LookupResult out{};
    if (q.scope_id >= scope_count) { out.state = LookupState::invalid_scope; return out; }
    std::uint32_t scope = q.scope_id;
    for (std::size_t depth = 0; depth < scope_count; ++depth) {
        std::size_t matches = 0;
        std::uint32_t selected = 0;
        for (std::size_t i = 0; i < row_count; ++i) {
            if (rows[i].name_id == q.name_id && rows[i].scope_id == scope) {
                selected = rows[i].symbol_id;
                ++matches;
            }
        }
        if (matches) {
            out.symbol_id = selected;
            out.found = true;
            out.ambiguous = matches > 1;
            out.state = out.ambiguous ? LookupState::ambiguous : LookupState::found;
            return out;
        }
        const std::uint32_t parent = parents[scope];
        if (parent == lookup_root) return out;
        if (parent >= scope_count) { out.state = LookupState::invalid_parent; return out; }
        scope = parent;
    }
    out.state = LookupState::cycle;
    return out;
}

inline Outcome<std::vector<LookupResult>> lookup_cpu(const std::vector<SymbolRow>& rows,
        const std::vector<std::uint32_t>& parents, const std::vector<LookupQuery>& queries) {
    Outcome<std::vector<LookupResult>> out;
    out.value.reserve(queries.size());
    for (const auto& q : queries) {
        auto r = lookup_one(rows.data(), rows.size(), parents.data(), parents.size(), q);
        if (r.state == LookupState::invalid_scope || r.state == LookupState::invalid_parent || r.state == LookupState::cycle) {
            out.error = r.state == LookupState::invalid_scope ? "lookup scope is out of range" :
                        r.state == LookupState::invalid_parent ? "scope parent is out of range" : "scope parent cycle detected";
            out.value.clear();
            return out;
        }
        out.value.push_back(r);
    }
    return out;
}

Outcome<std::vector<LookupResult>> lookup_gpu(const std::vector<SymbolRow>& rows,
        const std::vector<std::uint32_t>& parents, const std::vector<LookupQuery>& queries);

} } // namespace cxc::gpu_compile
#undef CXC_LOOKUP_HD
