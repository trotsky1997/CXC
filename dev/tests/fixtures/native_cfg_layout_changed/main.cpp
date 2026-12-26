// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/cfg_layout_changed.h"
using opt::detail::cfg_layout_changed;
using std::vector;
int main() {
    std::size_t work=0;
    vector<std::uint32_t> empty;
    vector<std::uint32_t> a;
    if(cfg_layout_changed<true>(empty,a,&work)||work!=0)return 1;
    a.push_back(0xffffffffu);
    if(!cfg_layout_changed<true>(a,empty,&work)||work!=0)return 2;
    if(!cfg_layout_changed<true>(empty,a,&work)||work!=0)return 3;
    vector<std::uint32_t> b;
    b.push_back(0xffffffffu);
    if(cfg_layout_changed<true>(a,b,&work)||work!=1)return 4;
    a.clear();b.clear();a.reserve(1024);b.reserve(1024);
    for(std::uint32_t i=0;i<1024;++i) {
        const auto value=(i==1023?0xffffffffu:i);
        a.push_back(value);b.push_back(value);
    }
    work=0;
    if(cfg_layout_changed<true>(a,b,&work)||work!=1024)return 5;
    b[0]=0xffffffffu;work=0;
    if(!cfg_layout_changed<true>(a,b,&work)||work!=1)return 6;
    b[0]=0;b[511]=0xffffffffu;work=0;
    if(!cfg_layout_changed<true>(a,b,&work)||work!=512)return 7;
    b[511]=511;b[1023]=0;work=0;
    if(!cfg_layout_changed<true>(a,b,&work)||work!=1024)return 8;
    b[1023]=0xffffffffu;work=0;
    if(cfg_layout_changed<true>(a,b,&work)||work!=1024)return 9;
    if(cfg_layout_changed(a,b))return 10;
    // Real existing CFG sequence consumes the changed Boolean then swaps.
    b[17]=0xffffffffu;
    if(!cfg_layout_changed(b,a)||cfg_layout_changed(a,a))return 11;
    a.swap(b); if(a[17]!=0xffffffffu||b[17]!=17u)return 12;
    if(!cfg_layout_changed(a,b))return 13;
    return 42;
}
