// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"

namespace {
int callback_count=0;
void changed(std::ios_base::event event,std::ios_base& stream,int index){
    if(event==std::ios_base::copyfmt_event){++callback_count;stream.iword(index)+=1;}
}
}
int main(){
    const int index=std::ios_base::xalloc();
    std::ostringstream source,destination;source.iword(index)=8;source.register_callback(changed,index);
    destination.copyfmt(source);
    runtime_unit::expect(source.iword(index)==8&&destination.iword(index)==9&&callback_count==1);
    return runtime_unit::finish();
}
