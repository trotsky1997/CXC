// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/cfg_stamp_dead.h"
using opt::detail::cfg_reset_stamps;
using opt::detail::cfg_has_dead_block;
int main() {
    std::size_t writes=0,reads=0;
    std::vector<std::uint32_t> stamped;
    std::vector<std::uint8_t> dead;
    cfg_reset_stamps<true>(stamped,&writes);
    if(writes!=0||cfg_has_dead_block<true>(dead,&reads)||reads!=0)return 1;
    stamped.reserve(1024);dead.reserve(1024);
    for(std::uint32_t i=0;i<1024;++i) {
        stamped.push_back(i==1023?0xffffffffu:i);
        dead.push_back(i%2==0?2:255);
    }
    auto* stamp_memory=stamped.data();auto* dead_memory=dead.data();
    auto stamp_capacity=stamped.capacity(), dead_capacity=dead.capacity();
    cfg_reset_stamps<true>(stamped,&writes);
    if(writes!=1024)return 2;
    for(unsigned i=0;i<1024;++i)if(stamped[i]!=0)return 3;
    cfg_reset_stamps<true>(stamped,&writes);
    if(writes!=2048)return 4; // still writes existing zero values
    stamped[0]=42;stamped[1023]=0xffffffffu;
    cfg_reset_stamps(stamped);
    for(unsigned i=0;i<1024;++i)if(stamped[i]!=0)return 5;
    reads=0;
    if(cfg_has_dead_block<true>(dead,&reads)||reads!=1024)return 6;
    dead[0]=1;reads=0;
    if(!cfg_has_dead_block<true>(dead,&reads)||reads!=1)return 7;
    dead[0]=2;dead[511]=1;reads=0;
    if(!cfg_has_dead_block<true>(dead,&reads)||reads!=512)return 8;
    dead[511]=255;dead[1023]=1;reads=0;
    if(!cfg_has_dead_block<true>(dead,&reads)||reads!=1024)return 9;
    if(!cfg_has_dead_block(dead))return 10;
    dead[1023]=255;if(cfg_has_dead_block(dead))return 11;
    if(stamped.data()!=stamp_memory||dead.data()!=dead_memory||
       stamped.capacity()!=stamp_capacity||dead.capacity()!=dead_capacity)return 12;
    return 42;
}
