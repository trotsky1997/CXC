// SPDX-License-Identifier: Apache-2.0
#include <cx/native_allocation_api.hpp>
int allocation_lifetime() noexcept {
    void* p=::malloc(33ul);
    if(p==nullptr)return 0;
    void* q=p;
    ::free(q);
    return 1;
}
int main(){return allocation_lifetime();}
