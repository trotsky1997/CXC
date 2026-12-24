#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>

namespace cxc { namespace interpret {

// Sort count elements at base in ascending order. Element type is explicit;
// 32/64-bit integer kinds are accepted. I64 carries raw bits for unsigned_order.
Result<bool> integer_sort(Memory& memory, Address base, std::size_t count,
                          lowir::TypeKind element_kind, bool unsigned_order = false);

// Return the index of key in a sorted array, or -1 when it is absent.
// The array type is explicit and must be one of the supported integer kinds.
Result<std::int64_t> integer_binary_search(Memory& memory, Address base,
                                           std::size_t count, Scalar key, bool unsigned_order = false);

// Typed entry points for the cx_sort_i32/cx_bsearch_i32 family.
Result<bool> cx_sort_i32(Memory&, Address, std::size_t);
Result<bool> cx_sort_u32(Memory&, Address, std::size_t);
Result<bool> cx_sort_i64(Memory&, Address, std::size_t);
Result<bool> cx_sort_u64(Memory&, Address, std::size_t);
Result<std::int64_t> cx_bsearch_i32(Memory&, Address, std::size_t, Scalar);
Result<std::int64_t> cx_bsearch_u32(Memory&, Address, std::size_t, Scalar);
Result<std::int64_t> cx_bsearch_i64(Memory&, Address, std::size_t, Scalar);
Result<std::int64_t> cx_bsearch_u64(Memory&, Address, std::size_t, Scalar);

} } // namespace cxc::interpret
