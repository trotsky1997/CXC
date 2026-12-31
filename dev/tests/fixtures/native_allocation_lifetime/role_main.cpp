// SPDX-License-Identifier: Apache-2.0
#include <cx/native_allocation_api.hpp>

// Actual selected C ABI pair; a deliberately closed lexical allocation.
// No pointer arithmetic, pointee access, alias export or exception.
int allocation_lifetime() noexcept {
    void* p=::malloc(33ul);
    if(p==nullptr)return 0;
    ::free(p);
    return 1;
}
int main() {
    if(allocation_lifetime()!=1)return 1;
    return 42;
}
