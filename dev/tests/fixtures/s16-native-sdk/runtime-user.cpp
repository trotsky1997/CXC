// SPDX-License-Identifier: Apache-2.0
// Independent installed-only ordinary native SDK user.
#include <cstddef>
#include <cstdint>
#include <cstring>

static_assert(sizeof(std::size_t)==8);
static_assert(sizeof(std::uint32_t)==4&&sizeof(std::uint64_t)==8);
int main() {
    char storage[64];
    auto* p=storage;
    // Real bounded automatic bytes, overlapping move in both directions, real
    // nonconstant C-string comparison, no reads from uninitialized storage.
    std::memset(p,0,64);
    char source[]={'a','b','c','d','e',0};
    if(std::memcpy(p,source,6)!=p)return 2;
    if(std::strcmp(p,source)!=0||std::strlen(p)!=5)return 3;
    auto move=&std::memmove;
    if(move(p+1,p,5)!=p+1)return 4;
    p[6]=0;
    if(std::strcmp(p,"aabcde")!=0)return 5;
    if(move(p,p+1,6)!=p)return 6;
    if(std::memcmp(p,source,6)!=0)return 7;
    std::memset(p+8,0xA5,16);
    for(std::size_t i=0;i<16;++i)
        if(static_cast<unsigned char>(p[8+i])!=0xA5)return 8;
    if(std::memcmp(p+8,p+8,16)!=0)return 9;
    return 42;
}
