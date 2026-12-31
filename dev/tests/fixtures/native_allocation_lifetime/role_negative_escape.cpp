// SPDX-License-Identifier: Apache-2.0
#include <cx/native_allocation_api.hpp>
void* allocation_lifetime() noexcept {
    return ::malloc(33ul);
}
int main(){return allocation_lifetime()==nullptr;}
