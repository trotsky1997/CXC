// SPDX-License-Identifier: Apache-2.0
#include "cx/context_sort.hpp"
#include "cx/errno.hpp"

namespace {

struct IntOrderContext {
    bool descending;
    cx_size_t calls;
};

struct Record {
    int id;
    int priority;
    unsigned char tag[5];
};

struct RecordContext {
    bool by_priority;
    bool descending;
    cx_size_t calls;
};

int compare_ints_with_context(const void* left, const void* right, void* raw_context) {
    const int lhs = *static_cast<const int*>(left);
    const int rhs = *static_cast<const int*>(right);
    auto* ctx = static_cast<IntOrderContext*>(raw_context);
    if (ctx != nullptr) {
        ctx->calls += 1;
    }
    const int order = (lhs > rhs) - (lhs < rhs);
    if (ctx != nullptr && ctx->descending) {
        return -order;
    }
    return order;
}

int compare_ints_null_context(const void* left, const void* right, void* context) {
    (void)context;
    const int lhs = *static_cast<const int*>(left);
    const int rhs = *static_cast<const int*>(right);
    return (lhs > rhs) - (lhs < rhs);
}

int compare_records_with_context(const void* left, const void* right, void* raw_context) {
    const auto* lhs = static_cast<const Record*>(left);
    const auto* rhs = static_cast<const Record*>(right);
    auto* ctx = static_cast<RecordContext*>(raw_context);
    if (ctx != nullptr) {
        ctx->calls += 1;
    }
    const bool use_priority = (ctx != nullptr) && ctx->by_priority;
    const int lhs_field = use_priority ? lhs->priority : lhs->id;
    const int rhs_field = use_priority ? rhs->priority : rhs->id;
    const int order = (lhs_field > rhs_field) - (lhs_field < rhs_field);
    if (ctx != nullptr && ctx->descending) {
        return -order;
    }
    return order;
}

bool reset_errno() {
    int* slot = cx_errno_location();
    if (slot == nullptr) {
        return false;
    }
    *slot = 0;
    return true;
}

int current_errno() {
    int* slot = cx_errno_location();
    return slot != nullptr ? *slot : -1;
}

bool test_ascending_and_descending_ints() {
    int values[] = {42, -7, 0, 19, -7, 100, -2147483647 - 1, 2147483647, 5};
    constexpr cx_size_t count = sizeof(values) / sizeof(values[0]);

    const int expected_asc[count] = {-2147483647 - 1, -7, -7, 0, 5, 19, 42, 100, 2147483647};
    IntOrderContext asc_ctx{false, 0};
    if (!reset_errno()) return false;
    if (cx_qsort_context(values, count, sizeof(values[0]), compare_ints_with_context, &asc_ctx) != 0) {
        return false;
    }
    if (current_errno() != 0 || asc_ctx.calls == 0) {
        return false;
    }
    for (cx_size_t i = 0; i < count; ++i) {
        if (values[i] != expected_asc[i]) {
            return false;
        }
    }

    const int present_keys[] = {-2147483647 - 1, -7, 19, 2147483647};
    for (cx_size_t i = 0; i < sizeof(present_keys) / sizeof(present_keys[0]); ++i) {
        if (!reset_errno()) return false;
        asc_ctx.calls = 0;
        void* hit = cx_bsearch_context(&present_keys[i], values, count, sizeof(values[0]),
                                       compare_ints_with_context, &asc_ctx);
        if (hit == nullptr || current_errno() != 0 || asc_ctx.calls == 0) {
            return false;
        }
        const int* found = static_cast<const int*>(hit);
        if (found < values || found >= values + count || *found != present_keys[i]) {
            return false;
        }
    }

    const int missing_keys[] = {-8, 6, 200};
    for (cx_size_t i = 0; i < sizeof(missing_keys) / sizeof(missing_keys[0]); ++i) {
        if (!reset_errno()) return false;
        void* miss = cx_bsearch_context(&missing_keys[i], values, count, sizeof(values[0]),
                                        compare_ints_with_context, &asc_ctx);
        if (miss != nullptr || current_errno() != 0) {
            return false;
        }
    }

    const int expected_desc[count] = {2147483647, 100, 42, 19, 5, 0, -7, -7, -2147483647 - 1};
    IntOrderContext desc_ctx{true, 0};
    if (!reset_errno()) return false;
    if (cx_qsort_context(values, count, sizeof(values[0]), compare_ints_with_context, &desc_ctx) != 0) {
        return false;
    }
    if (current_errno() != 0 || desc_ctx.calls == 0) {
        return false;
    }
    for (cx_size_t i = 0; i < count; ++i) {
        if (values[i] != expected_desc[i]) {
            return false;
        }
    }

    for (cx_size_t i = 0; i < sizeof(present_keys) / sizeof(present_keys[0]); ++i) {
        if (!reset_errno()) return false;
        void* hit = cx_bsearch_context(&present_keys[i], values, count, sizeof(values[0]),
                                       compare_ints_with_context, &desc_ctx);
        if (hit == nullptr || current_errno() != 0) {
            return false;
        }
        if (*static_cast<const int*>(hit) != present_keys[i]) {
            return false;
        }
    }
    for (cx_size_t i = 0; i < sizeof(missing_keys) / sizeof(missing_keys[0]); ++i) {
        if (!reset_errno()) return false;
        void* miss = cx_bsearch_context(&missing_keys[i], values, count, sizeof(values[0]),
                                        compare_ints_with_context, &desc_ctx);
        if (miss != nullptr || current_errno() != 0) {
            return false;
        }
    }

    return true;
}

bool test_struct_payload_contexts() {
    Record records[] = {
        {30, 2, {0xA1, 0xA2, 0xA3, 0xA4, 0xA5}},
        {10, 5, {0xB1, 0xB2, 0xB3, 0xB4, 0xB5}},
        {50, 1, {0xC1, 0xC2, 0xC3, 0xC4, 0xC5}},
        {20, 4, {0xD1, 0xD2, 0xD3, 0xD4, 0xD5}},
        {40, 3, {0xE1, 0xE2, 0xE3, 0xE4, 0xE5}},
    };
    constexpr cx_size_t count = sizeof(records) / sizeof(records[0]);

    RecordContext by_prio_asc{true, false, 0};
    if (!reset_errno()) return false;
    if (cx_qsort_context(records, count, sizeof(Record), compare_records_with_context, &by_prio_asc) != 0) {
        return false;
    }
    if (current_errno() != 0 || by_prio_asc.calls == 0) {
        return false;
    }
    const int expected_ids_by_prio[count] = {50, 30, 40, 20, 10};
    const unsigned char expected_tag_prefix[count] = {0xC1, 0xA1, 0xE1, 0xD1, 0xB1};
    for (cx_size_t i = 0; i < count; ++i) {
        if (records[i].priority != static_cast<int>(i + 1) ||
            records[i].id != expected_ids_by_prio[i]) {
            return false;
        }
        for (cx_size_t b = 0; b < 5; ++b) {
            if (records[i].tag[b] != static_cast<unsigned char>(expected_tag_prefix[i] + b)) {
                return false;
            }
        }
    }

    Record prio_key{0, 4, {0, 0, 0, 0, 0}};
    if (!reset_errno()) return false;
    void* prio_hit = cx_bsearch_context(&prio_key, records, count, sizeof(Record),
                                        compare_records_with_context, &by_prio_asc);
    if (prio_hit == nullptr || current_errno() != 0) {
        return false;
    }
    const auto* found_prio = static_cast<const Record*>(prio_hit);
    if (found_prio->id != 20 || found_prio->tag[4] != 0xD5) {
        return false;
    }

    RecordContext by_id_desc{false, true, 0};
    if (!reset_errno()) return false;
    if (cx_qsort_context(records, count, sizeof(Record), compare_records_with_context, &by_id_desc) != 0) {
        return false;
    }
    for (cx_size_t i = 0; i < count; ++i) {
        const int expected_id = static_cast<int>((count - i) * 10);
        if (records[i].id != expected_id) {
            return false;
        }
    }

    Record id_key{30, 0, {0, 0, 0, 0, 0}};
    if (!reset_errno()) return false;
    void* id_hit = cx_bsearch_context(&id_key, records, count, sizeof(Record),
                                      compare_records_with_context, &by_id_desc);
    if (id_hit == nullptr || current_errno() != 0) {
        return false;
    }
    const auto* found_id = static_cast<const Record*>(id_hit);
    if (found_id->priority != 2 || found_id->tag[0] != 0xA1) {
        return false;
    }

    return true;
}

bool test_null_context_and_uniform_inputs() {
    int uniform[] = {9, 9, 9, 9};
    if (!reset_errno()) return false;
    if (cx_qsort_context(uniform, 4, sizeof(int), compare_ints_null_context, nullptr) != 0) {
        return false;
    }
    if (current_errno() != 0) {
        return false;
    }
    for (cx_size_t i = 0; i < 4; ++i) {
        if (uniform[i] != 9) {
            return false;
        }
    }

    int key = 9;
    void* hit = cx_bsearch_context(&key, uniform, 4, sizeof(int), compare_ints_null_context, nullptr);
    if (hit == nullptr || current_errno() != 0 || *static_cast<const int*>(hit) != 9) {
        return false;
    }

    int missing = 8;
    void* miss = cx_bsearch_context(&missing, uniform, 4, sizeof(int), compare_ints_null_context, nullptr);
    if (miss != nullptr || current_errno() != 0) {
        return false;
    }

    return true;
}

bool test_empty_and_single_boundaries() {
    IntOrderContext ctx{false, 0};
    int key = 12;

    if (!reset_errno()) return false;
    if (cx_qsort_context(nullptr, 0, sizeof(int), compare_ints_with_context, &ctx) != 0) {
        return false;
    }
    if (current_errno() != 0 || ctx.calls != 0) {
        return false;
    }

    if (!reset_errno()) return false;
    if (cx_bsearch_context(&key, nullptr, 0, sizeof(int), compare_ints_with_context, &ctx) != nullptr) {
        return false;
    }
    if (current_errno() != 0 || ctx.calls != 0) {
        return false;
    }

    int single[] = {12};
    if (!reset_errno()) return false;
    if (cx_qsort_context(single, 0, sizeof(int), compare_ints_with_context, &ctx) != 0) {
        return false;
    }
    if (current_errno() != 0 || ctx.calls != 0) {
        return false;
    }

    if (!reset_errno()) return false;
    if (cx_qsort_context(single, 1, sizeof(int), compare_ints_with_context, &ctx) != 0) {
        return false;
    }
    if (single[0] != 12 || current_errno() != 0 || ctx.calls != 0) {
        return false;
    }

    if (!reset_errno()) return false;
    void* single_hit = cx_bsearch_context(&key, single, 1, sizeof(int), compare_ints_with_context, &ctx);
    if (single_hit != single || current_errno() != 0 || ctx.calls != 1) {
        return false;
    }

    int other_key = 99;
    if (!reset_errno()) return false;
    void* single_miss = cx_bsearch_context(&other_key, single, 1, sizeof(int), compare_ints_with_context, &ctx);
    if (single_miss != nullptr || current_errno() != 0) {
        return false;
    }

    return true;
}

bool test_error_boundaries() {
    int items[] = {3, 1, 2};
    int key = 2;
    IntOrderContext ctx{false, 0};

    // Null comparator on empty and non-empty inputs.
    if (!reset_errno()) return false;
    if (cx_qsort_context(nullptr, 0, sizeof(int), nullptr, &ctx) != -1 || current_errno() != CX_EINVAL) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_qsort_context(items, 3, sizeof(int), nullptr, &ctx) != -1 || current_errno() != CX_EINVAL) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_bsearch_context(&key, items, 3, sizeof(int), nullptr, &ctx) != nullptr || current_errno() != CX_EINVAL) {
        return false;
    }

    // Zero element width on empty and non-empty inputs.
    if (!reset_errno()) return false;
    if (cx_qsort_context(items, 0, 0, compare_ints_with_context, &ctx) != -1 || current_errno() != CX_EINVAL) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_qsort_context(items, 3, 0, compare_ints_with_context, &ctx) != -1 || current_errno() != CX_EINVAL) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_bsearch_context(&key, items, 3, 0, compare_ints_with_context, &ctx) != nullptr || current_errno() != CX_EINVAL) {
        return false;
    }

    // Null array with positive element count.
    if (!reset_errno()) return false;
    if (cx_qsort_context(nullptr, 3, sizeof(int), compare_ints_with_context, &ctx) != -1 || current_errno() != CX_EINVAL) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_bsearch_context(&key, nullptr, 3, sizeof(int), compare_ints_with_context, &ctx) != nullptr || current_errno() != CX_EINVAL) {
        return false;
    }

    // Null search key on empty and non-empty inputs.
    if (!reset_errno()) return false;
    if (cx_bsearch_context(nullptr, nullptr, 0, sizeof(int), compare_ints_with_context, &ctx) != nullptr || current_errno() != CX_EINVAL) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_bsearch_context(nullptr, items, 3, sizeof(int), compare_ints_with_context, &ctx) != nullptr || current_errno() != CX_EINVAL) {
        return false;
    }

    return ctx.calls == 0;
}

bool test_overflow_boundaries() {
    int items[] = {7, 3};
    int key = 3;
    IntOrderContext ctx{false, 0};

    constexpr cx_size_t kMaxByteSpan = (~static_cast<cx_size_t>(0)) >> 1;
    constexpr cx_size_t kOverflowIntCount = (kMaxByteSpan / sizeof(int)) + 1;
    constexpr cx_size_t kMaxWidth = ~static_cast<cx_size_t>(0);

    if (!reset_errno()) return false;
    if (cx_qsort_context(items, kOverflowIntCount, sizeof(int), compare_ints_with_context, &ctx) != -1 ||
        current_errno() != CX_EOVERFLOW) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_qsort_context(items, 2, kMaxWidth, compare_ints_with_context, &ctx) != -1 ||
        current_errno() != CX_EOVERFLOW) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_qsort_context(items, 1, kMaxByteSpan + 1, compare_ints_with_context, &ctx) != -1 ||
        current_errno() != CX_EOVERFLOW) {
        return false;
    }

    if (!reset_errno()) return false;
    if (cx_bsearch_context(&key, items, kOverflowIntCount, sizeof(int), compare_ints_with_context, &ctx) != nullptr ||
        current_errno() != CX_EOVERFLOW) {
        return false;
    }
    if (!reset_errno()) return false;
    if (cx_bsearch_context(&key, items, 1, kMaxByteSpan + 1, compare_ints_with_context, &ctx) != nullptr ||
        current_errno() != CX_EOVERFLOW) {
        return false;
    }

    return ctx.calls == 0 && items[0] == 7 && items[1] == 3;
}

}  // namespace

int main() {
    if (!test_ascending_and_descending_ints()) return 1;
    if (!test_struct_payload_contexts()) return 2;
    if (!test_null_context_and_uniform_inputs()) return 3;
    if (!test_empty_and_single_boundaries()) return 4;
    if (!test_error_boundaries()) return 5;
    if (!test_overflow_boundaries()) return 6;
    return 0;
}
