// SPDX-License-Identifier: Apache-2.0
#include "sema/subobject_address.h"
#include "types/fundamental_type_count.h"

// Actual complete project record; the consumer only carries its identity.
const sema::UnionSelection* selection_owner() {
    static const sema::UnionSelection selection = {nullptr,nullptr,42};
    return &selection;
}
unsigned actual_fundamental_count() {
    static_assert(kFundamentalTypeCount==static_cast<unsigned>(FundamentalType::Char8T)+1);
    unsigned actual_extent[kFundamentalTypeCount] = {};
    return sizeof(actual_extent)/sizeof(actual_extent[0]);
}
long long selection_offset(const sema::UnionSelection* selection) {
    return selection->offset;
}
