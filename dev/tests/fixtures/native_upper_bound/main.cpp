// Actual selected upper_bound; exact original lexer run type and comparator direction.
#include <algorithm>
#include <cstdint>
#include "gpu_compile/native_lexical_hints.hpp"
using Run=cxc::gpu_compile::PhysicalLexRun;
struct Key { uint32_t value; };
struct OneWay {
    unsigned* comparisons;
    bool operator()(const Key& k,const uint32_t& x) const {++*comparisons;return k.value<x;}
};
struct RunLess {
    unsigned* comparisons;
    bool operator()(uint32_t key,const Run& run) const {++*comparisons;return key<run.first;}
};
struct Counts { unsigned reads=0,steps=0,comparisons=0; };
struct Cursor {
    const uint32_t* at;Counts* counts;
    const uint32_t& operator*() const {++counts->reads;return *at;}
    Cursor& operator++() {++counts->steps;++at;return *this;}
    bool operator!=(const Cursor& other)const{return at!=other.at;}
};
struct ForwardLess {
    Counts* counts;
    bool operator()(const Key& k,const uint32_t& x)const{++counts->comparisons;return k.value<x;}
};
static uint32_t decimal_end(const std::vector<Run>& runs,uint32_t offset,unsigned& count) {
    auto at=std::upper_bound(runs.begin(),runs.end(),offset,RunLess{&count});
    if(at==runs.begin())return UINT32_MAX;
    --at;
    return offset<at->second?at->second:UINT32_MAX;
}
int main() {
    const uint32_t* empty=nullptr;
    if(std::upper_bound(empty,empty,0u)!=empty)return 1;
    const uint32_t values[]={1,2,2,2,5};
    if(std::upper_bound(values,values+5,0u)!=values||
       std::upper_bound(values,values+5,2u)!=values+4||
       std::upper_bound(values,values+5,5u)!=values+5||
       std::upper_bound(values,values+5,UINT32_MAX)!=values+5)return 2;
    unsigned comparisons=0;
    if(std::upper_bound(values,values+5,Key{2},OneWay{&comparisons})!=values+4||comparisons!=3)return 3;
    comparisons=0;
    if(std::upper_bound(values,values+1,Key{0},OneWay{&comparisons})!=values||comparisons!=1)return 4;
    comparisons=0;
    if(std::upper_bound(empty,empty,Key{0},OneWay{&comparisons})!=empty||comparisons!=0)return 5;
    const uint32_t walk[]={0,1,1,2,5,5,5,9,10};
    Counts c;
    Cursor first{walk,&c},last{walk+9,&c};
    auto result=std::upper_bound(first,last,Key{5},ForwardLess{&c});
    if(result.at!=walk+7||c.reads!=3||c.comparisons!=3||c.steps!=18)return 6;
    c=Counts{};
    result=std::upper_bound(first,last,Key{11},ForwardLess{&c});
    if(result.at!=walk+9||c.reads!=3||c.comparisons!=3||c.steps!=18)return 7;
    c=Counts{};
    result=std::upper_bound(first,first,Key{0},ForwardLess{&c});
    if(result.at!=walk||c.reads!=0||c.comparisons!=0||c.steps!=0)return 8;
    std::vector<Run> runs;
    comparisons=0;
    if(decimal_end(runs,0,comparisons)!=UINT32_MAX||comparisons!=0)return 9;
    runs.reserve(256);
    for(uint32_t i=0;i<256;++i)runs.push_back(Run{2+3*i,4+3*i});
    unsigned total=0;
    for(uint32_t offset=0;offset<770;++offset) {
        comparisons=0;
        uint32_t expected=UINT32_MAX;
        if(offset>=2) {
            const uint32_t i=(offset-2)/3;
            if(i<256 && offset<4+3*i)expected=4+3*i;
        }
        if(decimal_end(runs,offset,comparisons)!=expected||comparisons>9||comparisons<8)return 10;
        total+=comparisons;
    }
    if(total!=6165||runs.size()!=256||runs[0].first!=2||runs[255].second!=769)return 11;
    runs.clear();runs.push_back(Run{UINT32_MAX-5,UINT32_MAX-3});
    runs.push_back(Run{UINT32_MAX-2,UINT32_MAX});
    comparisons=0;
    if(decimal_end(runs,UINT32_MAX-6,comparisons)!=UINT32_MAX||
       decimal_end(runs,UINT32_MAX-5,comparisons)!=UINT32_MAX-3||
       decimal_end(runs,UINT32_MAX-3,comparisons)!=UINT32_MAX||
       decimal_end(runs,UINT32_MAX-2,comparisons)!=UINT32_MAX||
       decimal_end(runs,UINT32_MAX,comparisons)!=UINT32_MAX||
       comparisons>10)return 12;
    // The original helper's sentinel overlaps a maximal end, so separately
    // verify upper_bound itself finds the last run for this boundary.
    comparisons=0;
    if(std::upper_bound(runs.begin(),runs.end(),UINT32_MAX-2,RunLess{&comparisons})!=runs.end()||
       comparisons!=1)return 13;
    return 42;
}
