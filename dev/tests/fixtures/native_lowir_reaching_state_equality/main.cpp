// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_reaching_state_equality.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;
using State=std::vector<std::set<std::uint32_t>>;

int main(){
    State states[4],empty,shorter;
    shorter.resize(2);
    const uint32_t base[2][3]={{0,7,UINT32_MAX},{9,42,UINT32_MAX-1}};
    uint32_t keys[4][2][3]{};
    const uint32_t* owners[4][2][3]{};
    for(uint32_t s=0;s<4;++s){
        states[s].resize(3);
        for(uint32_t g=0;g<2;++g){
            auto& set=states[s][g==0?0:2];
            for(uint32_t k=0;k<3;++k){
                keys[s][g][k]=base[g][k];
                if(s==2&&g==0&&k==0)keys[s][g][k]=1;
                if(s==3&&g==1&&k==2)keys[s][g][k]=UINT32_MAX;
            }
            for(uint32_t k=0;k<3;++k){
                const uint32_t at=s==1?2-k:k;
                if(!set.insert(keys[s][g][at]).second)return 1;
            }
            if(set.size()!=3||!states[s][1].empty())return 2;
            for(uint32_t k=0;k<3;++k){
                auto it=set.find(keys[s][g][k]);
                if(it==set.end()||*it!=keys[s][g][k])return 3;
                owners[s][g][k]=&*it;
            }
        }
    }
    auto& out=cx::native::standard_output();
    if(!cx::native::output_write(out,"query-begin\n",12)||!cx::native::output_flush(out))return 4;
    for(uint32_t i=0;i<32;++i){
        if(!detail::same_reaching_state(empty,empty)||
           detail::same_reaching_state(empty,states[0])||
           detail::same_reaching_state(states[0],shorter)||
           !detail::same_reaching_state(states[0],states[1])||
           !detail::same_reaching_state(states[1],states[0])||
           detail::same_reaching_state(states[0],states[2])||
           detail::same_reaching_state(states[0],states[3])||
           !detail::same_reaching_state(states[0],states[0]))return 5;
    }
    if(!cx::native::output_write(out,"query-end\n",10)||!cx::native::output_flush(out))return 6;
    for(uint32_t s=0;s<4;++s){
        if(states[s].size()!=3||!states[s][1].empty())return 7;
        for(uint32_t g=0;g<2;++g){
            const auto& set=states[s][g==0?0:2];
            if(set.size()!=3)return 8;
            for(uint32_t k=0;k<3;++k){
                auto it=set.find(keys[s][g][k]);
                if(it==set.end()||*it!=keys[s][g][k]||&*it!=owners[s][g][k])return 9;
            }
        }
    }
    if(!empty.empty()||shorter.size()!=2||!shorter[0].empty()||!shorter[1].empty())return 10;
    return 42;
}
