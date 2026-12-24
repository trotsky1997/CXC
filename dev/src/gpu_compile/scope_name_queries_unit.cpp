#include "scope_name_queries.hpp"

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "scope name query test failed: %s\n", message);
        std::exit(EXIT_FAILURE);
    }
}

ScopeColumns make_columns() {
    ScopeColumns columns;
    // Global scope, function scope, nested block, sibling block.
    columns.scopes = {{10, lookup_root, 0}, {20, 0, 0}, {30, 1, 0}, {40, 0, 0}};
    columns.parents = {lookup_root, 0, 1, 0};
    columns.names = {"value", "Value", "item", "absent"};
    columns.rows = {
        {0, 0, 100}, {1, 0, 101}, {0, 1, 102},
        {2, 1, 103}, {2, 1, 104}, {2, 1, 103}, {0, 3, 105}
    };
    return columns;
}

void check_result(const ScopeNameBatch& batch, std::size_t index, ScopeNameState state,
                  std::uint32_t scope, std::size_t count, std::size_t stored) {
    const auto& r = batch.results.at(index);
    require(r.state == state, "state");
    require(r.scope_id == scope, "scope");
    require(r.match_count == count, "match count");
    require(r.stored_count == stored, "stored count");
}

#ifdef CXC_SCOPE_QUERY_TEST_CUDA
void compare_gpu(const ScopeColumns& columns, const std::vector<LookupQuery>& queries,
                 std::size_t capacity) {
    const auto cpu = scope_name_queries_cpu(columns, queries, capacity);
    const auto gpu = scope_name_queries_gpu(columns, queries, capacity);
    require(static_cast<bool>(cpu), "CPU batch");
    if (!gpu) std::fprintf(stderr, "CUDA: %s\n", gpu.error.c_str());
    require(static_cast<bool>(gpu), "GPU batch");
    require(cpu.value.results.size() == gpu.value.results.size(), "result sizes");
    require(cpu.value.symbols == gpu.value.symbols, "symbol buffers");
    for (std::size_t i = 0; i < queries.size(); ++i) {
        const auto& a = cpu.value.results[i];
        const auto& b = gpu.value.results[i];
        require(a.state == b.state && a.scope_id == b.scope_id &&
                a.unsupported == b.unsupported && a.match_count == b.match_count &&
                a.stored_count == b.stored_count, "CPU/GPU result");
    }
}
#endif

} // namespace

int main() {
    auto columns = make_columns();
    std::uint32_t id = lookup_root;
    require(scope_name_id(columns.names, "Value", id) && id == 1, "case-sensitive spelling");
    require(!scope_name_id(columns.names, "VALUE", id), "unknown spelling");
    require(!scope_name_id(columns.names, "", id), "empty spelling");
    const std::vector<LookupQuery> queries = {
        {0, 2}, {1, 2}, {2, 2}, {3, 2}, {0, 3}, {0, 0}, {4, 0}, {0, 4}
    };
    auto batch = scope_name_queries_cpu(columns, queries, 2);
    require(static_cast<bool>(batch), "batch success");
    check_result(batch.value, 0, ScopeNameState::found, 1, 1, 1);
    check_result(batch.value, 1, ScopeNameState::found, 0, 1, 1);
    check_result(batch.value, 2, ScopeNameState::ambiguous, 1, 2, 2);
    check_result(batch.value, 3, ScopeNameState::missing, lookup_root, 0, 0);
    check_result(batch.value, 4, ScopeNameState::found, 3, 1, 1);
    check_result(batch.value, 5, ScopeNameState::found, 0, 1, 1);
    check_result(batch.value, 6, ScopeNameState::invalid_name, lookup_root, 0, 0);
    check_result(batch.value, 7, ScopeNameState::invalid_scope, lookup_root, 0, 0);
    require(batch.value.symbols[0] == 102 && batch.value.symbols[2] == 101 &&
            batch.value.symbols[4] == 103 && batch.value.symbols[5] == 104 &&
            batch.value.symbols[8] == 105, "binding IDs and order");
    auto limited = scope_name_queries_cpu(columns, queries, 1);
    require(static_cast<bool>(limited), "limited batch");
    check_result(limited.value, 2, ScopeNameState::ambiguous, 1, 2, 1);
    require(limited.value.symbols[2] == 103, "bounded first match");
    auto count_only = scope_name_queries_cpu(columns, queries, 0);
    require(static_cast<bool>(count_only) && count_only.value.symbols.empty(), "count only");
    check_result(count_only.value, 2, ScopeNameState::ambiguous, 1, 2, 0);
#ifdef CXC_SCOPE_QUERY_TEST_CUDA
    compare_gpu(columns, queries, 2);
    compare_gpu(columns, queries, 1);
    compare_gpu(columns, queries, 0);
#endif
    columns.scopes[1].unsupported = scope_has_using_directives;
    auto unsupported = scope_name_queries_cpu(columns, {{1, 2}, {0, 1}}, 2);
    require(static_cast<bool>(unsupported), "unsupported batch");
    check_result(unsupported.value, 0, ScopeNameState::unsupported, 1, 0, 0);
    require(unsupported.value.results[0].unsupported == scope_has_using_directives, "unsupported flags");
    columns.scopes[1].unsupported = 0;
    columns.parents[1] = 2;
    auto cycle = scope_name_queries_cpu(columns, {{3, 2}}, 1);
    require(static_cast<bool>(cycle), "cycle batch");
    check_result(cycle.value, 0, ScopeNameState::cycle, lookup_root, 0, 0);
    columns.parents[1] = 99;
    auto invalid = scope_name_queries_cpu(columns, {{3, 2}}, 1);
    require(static_cast<bool>(invalid), "invalid parent batch");
    check_result(invalid.value, 0, ScopeNameState::invalid_parent, lookup_root, 0, 0);
#ifdef CXC_SCOPE_QUERY_TEST_CUDA
    compare_gpu(columns, {{3, 2}}, 1);
#endif
    auto overflow = scope_name_queries_cpu(columns, queries, std::numeric_limits<std::size_t>::max());
    require(!overflow, "capacity overflow rejected");
    columns.parents.pop_back();
    auto malformed = scope_name_queries_cpu(columns, queries, 1);
    require(!malformed, "column length mismatch rejected");
    auto empty = scope_name_queries_cpu(ScopeColumns{}, {}, 0);
    require(static_cast<bool>(empty) && empty.value.results.empty(), "empty batch");
    return EXIT_SUCCESS;
}
