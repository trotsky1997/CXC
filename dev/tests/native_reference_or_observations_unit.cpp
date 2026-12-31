// SPDX-License-Identifier: Apache-2.0
#include "sema/semantic_unit.h"
#include <cassert>
#include <iostream>
int main(){
    sema::LogicalOrBaseObservations o;
    sema::Type a{},b{};
    int site1=0,site2=0,site3=0;
    assert(o.find(&site1)==nullptr);
    o.remember(&site1,&a);assert(o.find(&site1)==&a);
    o.remember(&site1,&a);assert(o.find(&site1)==&a);
    o.remember(&site2,&b);assert(o.find(&site2)==&b);
    o.remember(&site1,&b);assert(o.find(&site1)==nullptr);
    o.remember(&site1,&a);assert(o.find(&site1)==nullptr);
    assert(o.find(&site2)==&b&&o.find(&site3)==nullptr);
    std::cout<<"Native logical-OR base observation identity PASS\n";
}
