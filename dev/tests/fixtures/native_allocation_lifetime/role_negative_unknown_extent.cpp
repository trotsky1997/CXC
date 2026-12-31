// SPDX-License-Identifier: Apache-2.0
#include <cx/native_allocation_api.hpp>
int allocation_lifetime(unsigned long extent) noexcept {
    void* p=::malloc(extent);
    if(p==nullptr)return 0;
    ::free(p);return 1;
}
int main(){return allocation_lifetime(33ul);}
