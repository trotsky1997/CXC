// SPDX-License-Identifier: Apache-2.0
// Run only under RLIMIT_DATA, with a deadline. A failed page allocation
// must release its bucket lock before returning, preserving all live slots.
#include <cstdlib>
using Byte=unsigned char;
namespace {Byte* slots[65536];}
int main() {
    unsigned n=0;
    for(;n<65536;++n) {
        auto* p=static_cast<Byte*>(std::malloc(4096));
        if(!p)break;
        slots[n]=p;
        p[0]=static_cast<Byte>(n);
        p[4095]=static_cast<Byte>(n+129);
    }
    if(!n||n==65536)return 1;
    // A second mmap must fail and unlock again. No new mapping is
    // required to free and take the only available slot in this class.
    if(std::malloc(4096))return 2;
    for(unsigned i=0;i<n;++i)
        if(slots[i][0]!=static_cast<Byte>(i)||slots[i][4095]!=static_cast<Byte>(i+129))return 3;
    std::free(slots[n-1]);
    auto* q=static_cast<Byte*>(std::malloc(4096));
    if(!q)return 4;
    q[4095]=32;
    std::free(q);
    for(unsigned i=0;i<n-1;++i)std::free(slots[i]);
    return 42;
}
