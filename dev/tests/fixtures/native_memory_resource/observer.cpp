// SPDX-License-Identifier: Apache-2.0
#include <vector>
#include <memory_resource>

std::pmr::memory_resource* default_from_other_unit() {
    std::pmr::vector<unsigned> values;
    return values.get_allocator().resource();
}
std::pmr::memory_resource* heap_from_other_unit() {
    return std::pmr::new_delete_resource();
}
