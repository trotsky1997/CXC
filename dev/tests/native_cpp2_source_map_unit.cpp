// SPDX-License-Identifier: Apache-2.0
#include "driver/native_cpp2_source_map.h"
#include <cassert>
#include <iostream>
#include <stdexcept>
using namespace driver;
int main(){
    NativeCpp2SourceMap map;
    const std::string original="// first\r\nname: (value: int)\rreturn value;\n";
    map.reset(original);
    std::string generated;
    const auto name=static_cast<uint32_t>(original.find("name"));
    const auto value=static_cast<uint32_t>(original.find("value"));
    const auto last=static_cast<uint32_t>(original.rfind("value"));
    map.append(generated,"na",name,2);
    map.append(generated,"me",name+2,2);
    map.append(generated,"(",name+4,1,false); // synthetic anchor at written colon
    map.append(generated,"value",value,5);
    map.append(generated,")",value,5,false);
    map.append(generated," ",UINT32_MAX,0,false);
    map.append(generated,"value",last,5);
    assert(generated=="name(value) value");
    assert(map.generated_bytes()==17&&map.segment_count()==6&&map.copied_bytes()==14&&
           map.anchored_bytes()==2&&map.unmapped_bytes()==1);
    NativeCpp2MappedPoint point;
    assert(map.point(0,point)&&point.exact&&point.offset==name&&point.line==2&&point.column==1);
    assert(map.point(3,point)&&point.exact&&point.column==4);
    const auto lookup=map.lookup_steps();
    assert(map.point(3,point)&&map.point_reuses()==1&&map.lookup_steps()==lookup);
    assert(map.point(4,point)&&!point.exact&&point.offset==name+4&&point.line==2&&point.column==5);
    assert(map.point(5,point)&&point.exact&&point.offset==value&&point.line==2&&point.column==8);
    assert(map.point(11,point)==false); // unmapped generated space
    assert(map.point(12,point)&&point.exact&&point.offset==last&&point.line==3&&point.column==8);
    assert(map.point(17,point)&&!point.exact&&point.offset==original.size()&&point.line==4&&point.column==1);
    assert(!map.point(18,point));
    uint32_t begin=0,end=0;
    assert(map.copied_range(0,4,begin,end)&&begin==name&&end==name+4);
    assert(map.copied_range(5,10,begin,end)&&begin==value&&end==value+5);
    assert(!map.copied_range(3,6,begin,end)&&!map.copied_range(4,5,begin,end)&&
           !map.copied_range(11,12,begin,end)&&!map.copied_range(17,18,begin,end));
    const auto old=generated;
    bool wrong=false;
    try{map.append(generated,"wrong",name,4);}catch(const std::invalid_argument&){wrong=true;}
    assert(wrong&&generated==old&&map.generated_bytes()==17);
    wrong=false;
    try{map.append(generated,"x",static_cast<uint32_t>(original.size())+1,1,false);}catch(const std::invalid_argument&){wrong=true;}
    assert(wrong&&generated==old);
    map.reset("\xef\xbb\xbf" "a\r\nb");
    generated.clear();map.append(generated,"a",3,1);map.append(generated,"b",6,1);
    assert(map.point(0,point)&&point.line==1&&point.column==1&&point.offset==3);
    assert(map.point(1,point)&&point.line==2&&point.column==1&&point.offset==6);
    assert(map.copied_bytes()==2&&map.segment_count()==2&&map.point_queries()==2);
    std::cout<<"NATIVE_CPP2_SOURCE_MAP_UNIT_PASS copied=14 anchored=2 unmapped=1 segments=6\n";
}
