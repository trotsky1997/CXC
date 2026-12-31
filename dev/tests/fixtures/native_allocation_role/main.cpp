// SPDX-License-Identifier: Apache-2.0
#include <cx/native_allocation_api.hpp>
#include <cx/freestanding_cstdlib.hpp>
#include <cx/owned_char_storage.hpp>

int main() {
    // The same selected declaration is visible as the global name and
    // std alias; including both roles must not emit duplicate identities.
    void* allocation=std::malloc(33ul);
    if(!allocation)return 1;
    ::free(allocation);

    cx::rt::owned_char_storage owner(16);
    if(!owner.valid()||owner.size()!=0||owner.capacity()!=0||owner.c_str()[0]!='\0')return 2;
    if(!owner.try_reserve(8)||owner.size()!=0||owner.capacity()!=8||owner.c_str()[0]!='\0')return 3;
    if(!owner.try_reserve(16)||owner.size()!=0||owner.capacity()!=16||owner.c_str()[0]!='\0')return 4;
    const char* const kept=owner.c_str();
    if(!owner.try_reserve(16)||!owner.try_reserve(4)||owner.c_str()!=kept||
       owner.size()!=0||owner.capacity()!=16||owner.c_str()[0]!='\0')return 5;
    if(owner.try_reserve(17)||owner.c_str()!=kept||owner.size()!=0||
       owner.capacity()!=16||owner.c_str()[0]!='\0')return 6;
    return 42;
}
