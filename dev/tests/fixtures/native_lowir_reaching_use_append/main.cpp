// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_reaching_use_append.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;

bool marker(const char* text,std::size_t size){
    auto& out=cx::native::standard_output();
    return cx::native::output_write(out,text,size)&&cx::native::output_flush(out);
}
int main(){
    std::set<uint32_t> empty,single,large;
    if(!single.insert(UINT32_MAX).second)return 1;
    const uint32_t* single_owner=&*single.begin();
    for(uint32_t k=65;k!=0;--k)if(!large.insert(k-1).second)return 2;
    if(!large.insert(UINT32_MAX).second||large.size()!=66)return 3;
    const uint32_t* owners[66]{};
    for(uint32_t k=0;k<66;++k){
        const auto key=k==65?UINT32_MAX:k;
        auto it=large.find(key);
        if(it==large.end()||*it!=key)return 4;
        owners[k]=&*it;
    }
    std::vector<ReachingDefinitionUse> rows;
    rows.reserve(4);
    auto* storage=rows.data();
    if(!marker("empty-begin\n",12))return 5;
    detail::append_reaching_definition_use(rows,0,3,empty);
    if(!marker("empty-end\n",10))return 6;
    if(!marker("single-begin\n",13))return 7;
    detail::append_reaching_definition_use(rows,17,4,single);
    if(!marker("single-end\n",11))return 8;
    if(!marker("large-begin\n",12))return 9;
    detail::append_reaching_definition_use(rows,UINT32_MAX-1,5,large);
    if(!marker("large-end\n",10))return 10;
    if(!marker("repeat-begin\n",13))return 11;
    detail::append_reaching_definition_use(rows,UINT32_MAX-1,5,large);
    if(!marker("repeat-end\n",11))return 12;
    if(rows.size()!=4||rows.data()!=storage||!rows[0].definitions.empty()||
       rows[0].slot!=0||rows[0].instruction!=3||rows[1].slot!=17||rows[1].instruction!=4||
       rows[1].definitions.size()!=1||rows[1].definitions[0]!=UINT32_MAX)return 13;
    if(rows[1].definitions.data()==single_owner||&*single.begin()!=single_owner||single.size()!=1)return 14;
    for(uint32_t r=2;r<4;++r){
        if(rows[r].slot!=UINT32_MAX-1||rows[r].instruction!=5||rows[r].definitions.size()!=66)return 15;
        for(uint32_t k=0;k<66;++k){
            const auto key=k==65?UINT32_MAX:k;
            if(rows[r].definitions[k]!=key||&rows[r].definitions[k]==owners[k])return 16;
            auto it=large.find(key);
            if(it==large.end()||&*it!=owners[k]||*it!=key)return 17;
        }
    }
    if(rows[2].definitions.data()==rows[3].definitions.data()||large.size()!=66||!empty.empty())return 18;
    rows[2].definitions[0]=99;
    if(rows[3].definitions[0]!=0||*large.begin()!=0)return 19;
    return 42;
}
