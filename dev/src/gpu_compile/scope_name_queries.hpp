#pragma once

#include "sema_scope_columns.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#if defined(__CUDACC__)
#define CXC_SCOPE_QUERY_HD __host__ __device__
#else
#define CXC_SCOPE_QUERY_HD
#endif

namespace cxc { namespace gpu_compile {

enum class ScopeNameState : std::uint8_t {
    missing, found, ambiguous, invalid_name, invalid_scope, invalid_parent,
    cycle, unsupported
};

struct ScopeNameResult {
    ScopeNameState state = ScopeNameState::missing;
    std::uint32_t scope_id = lookup_root;
    std::uint32_t unsupported = 0;
    std::size_t match_count = 0;
    std::size_t stored_count = 0;
};

struct ScopeNameBatch {
    // Query i owns symbols[i * capacity .. i * capacity + capacity).
    // Only the first results[i].stored_count entries in that slice are valid.
    std::size_t capacity = 0;
    std::vector<ScopeNameResult> results;
    std::vector<std::uint32_t> symbols;
};

// Names are compared byte for byte. IDs are local to the supplied columns.
inline bool scope_name_id(const std::vector<std::string>& names,
                          std::string_view spelling, std::uint32_t& id) noexcept {
    if (spelling.empty()) return false;
    for (std::size_t i = 0; i < names.size() && i < lookup_root; ++i) {
        if (std::string_view(names[i]) == spelling) {
            id = static_cast<std::uint32_t>(i);
            return true;
        }
    }
    return false;
}

// Walk only the lexical parent chain. The first matching scope hides all
// outer scopes. Distinct symbol IDs are returned in row order. A zero capacity
// still reports the full count and ambiguity. Unsupported scopes stop the walk.
// When capacity is nonzero, symbols must point to capacity writable entries.
CXC_SCOPE_QUERY_HD inline ScopeNameResult scope_name_query_one(
    const SymbolRow* rows, std::size_t row_count,
    const std::uint32_t* parents, const std::uint32_t* flags,
    std::size_t scope_count, std::size_t name_count, LookupQuery query,
    std::uint32_t* symbols, std::size_t capacity) noexcept {
    ScopeNameResult result{};
    if (query.name_id >= name_count) {
        result.state = ScopeNameState::invalid_name;
        return result;
    }
    if (query.scope_id >= scope_count) {
        result.state = ScopeNameState::invalid_scope;
        return result;
    }
    std::uint32_t scope = query.scope_id;
    for (std::size_t depth = 0; depth < scope_count; ++depth) {
        if (flags && flags[scope]) {
            result.state = ScopeNameState::unsupported;
            result.scope_id = scope;
            result.unsupported = flags[scope];
            return result;
        }
        for (std::size_t i = 0; i < row_count; ++i) {
            if (rows[i].scope_id != scope || rows[i].name_id != query.name_id)
                continue;
            // Repeated rows for the same binding do not create ambiguity.
            bool duplicate = false;
            for (std::size_t j = 0; j < i; ++j) {
                if (rows[j].scope_id == scope && rows[j].name_id == query.name_id &&
                    rows[j].symbol_id == rows[i].symbol_id) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) continue;
            if (result.stored_count < capacity)
                symbols[result.stored_count++] = rows[i].symbol_id;
            ++result.match_count;
        }
        if (result.match_count) {
            result.scope_id = scope;
            result.state = result.match_count == 1 ? ScopeNameState::found : ScopeNameState::ambiguous;
            return result;
        }
        const std::uint32_t parent = parents[scope];
        if (parent == lookup_root) return result;
        if (parent >= scope_count) {
            result.state = ScopeNameState::invalid_parent;
            return result;
        }
        scope = parent;
    }
    result.state = ScopeNameState::cycle;
    return result;
}

namespace scope_query_detail {

inline bool prepare(const ScopeColumns& columns, std::size_t query_count,
                    std::size_t capacity, std::vector<std::uint32_t>& flags,
                    ScopeNameBatch& batch, std::string& error) {
    if (columns.scopes.size() != columns.parents.size()) {
        error = "scope and parent column lengths differ";
        return false;
    }
    if (columns.scopes.size() > lookup_root || columns.names.size() > lookup_root) {
        error = "scope or name IDs exceed the dense ID range";
        return false;
    }
    if (capacity && query_count > std::numeric_limits<std::size_t>::max() / capacity) {
        error = "result capacity overflow";
        return false;
    }
    const std::size_t slots = query_count * capacity;
    if (slots > batch.symbols.max_size() || query_count > batch.results.max_size()) {
        error = "result size exceeds vector limits";
        return false;
    }
    flags.reserve(columns.scopes.size());
    for (const auto& scope : columns.scopes) flags.push_back(scope.unsupported);
    batch.capacity = capacity;
    batch.results.resize(query_count);
    batch.symbols.resize(slots);
    return true;
}

} // namespace scope_query_detail

// Each query has an independent state, including malformed chains and
// unsupported scopes. Batch errors describe invalid storage or backend failure.
inline Outcome<ScopeNameBatch> scope_name_queries_cpu(
    const ScopeColumns& columns, const std::vector<LookupQuery>& queries,
    std::size_t capacity) {
    Outcome<ScopeNameBatch> out;
    std::vector<std::uint32_t> flags;
    if (!scope_query_detail::prepare(columns, queries.size(), capacity, flags, out.value, out.error))
        return out;
    for (std::size_t i = 0; i < queries.size(); ++i) {
        auto* symbols = capacity ? out.value.symbols.data() + i * capacity : nullptr;
        out.value.results[i] = scope_name_query_one(
            columns.rows.data(), columns.rows.size(), columns.parents.data(), flags.data(),
            columns.parents.size(), columns.names.size(), queries[i], symbols, capacity);
    }
    return out;
}

Outcome<ScopeNameBatch> scope_name_queries_gpu(
    const ScopeColumns& columns, const std::vector<LookupQuery>& queries,
    std::size_t capacity);

} } // namespace cxc::gpu_compile

#undef CXC_SCOPE_QUERY_HD
