// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
struct MissingDefault { MissingDefault()=delete; };
struct CachedPower { unsigned long long fraction; int binary; int decimal; };
struct Limit {int value;};
int alive=0,created=0,destroyed=0,order=0;
struct Item {
    int value;
    Item(int x):value(x) {
        if(x==9)throw Limit{9};
        ++alive;++created;
    }
    Item(const Item&)=delete;
    ~Item() noexcept { --alive;++destroyed;order=order*10+value; }
};
int main(){
    static_assert(sizeof(std::array<int,4>)==16);
    static_assert(sizeof(std::array<unsigned char,400>)==400);
    static_assert(sizeof(std::array<char,512>)==512);
    static_assert(sizeof(std::array<std::array<char,2>,100>)==200);
    static_assert(sizeof(std::array<CachedPower,79>)==sizeof(CachedPower)*79);
    std::array<MissingDefault,0> zero{};
    if(!zero.empty()||zero.size()!=0||zero.max_size()!=0||zero.data()!=nullptr||
       zero.begin()!=zero.end()) return 1;
    std::array<int,4> a={1,2,3,4};
    const std::array<int,4> b={{5,6,7,8}};
    auto result=value_array(a);
    if(a[1]!=2||result[0]!=1||result[1]!=39||result[3]!=4)return 2;
    if(modify_array(a,result)!=42||a[0]!=42||a.size()!=4||a.max_size()!=4||a.empty())return 3;
    if(b.front()!=5||b.back()!=8||b.cbegin()!=b.data()||b.cend()-b.cbegin()!=4)return 4;
    a.fill(7);if(a.front()!=7||a.back()!=7||a.end()-a.begin()!=4)return 5;
    *a.data()=42;if(a[0]!=42||a[1]!=7)return 6;
    std::array<unsigned char,400> bytes{{255,0,128}};
    std::array<char,512> scratch{{}};
    std::array<std::array<char,2>,100> digits{{{{'0','1'}},{{'4','2'}}}};
    std::array<CachedPower,79> powers{{{42ULL,-2,3},{9ULL,-5,6}}};
    if(bytes[0]!=255||bytes[2]!=128||bytes[399]!=0||scratch[511]!=0||
       digits[1][0]!='4'||digits[1][1]!='2'||digits[99][1]!=0||
       powers[0].fraction!=42||powers[1].binary!=-5||powers[78].decimal!=0)return 7;
    scratch[511]='z';bytes[399]=42;if(scratch.back()!='z'||bytes.back()!=42)return 8;
    {
        std::array<Item,3> items{{Item(1),Item(2),Item(3)}};
        if(alive!=3||created!=3||items[1].value!=2)return 9;
    }
    if(alive!=0||destroyed!=3||order!=321)return 10;
    order=0;
    try { std::array<Item,3> aborted{{Item(4),Item(9),Item(6)}};return 11; }
    catch(const Limit& e) {if(e.value!=9)return 12;}
    if(alive!=0||created!=4||destroyed!=4||order!=4)return 13;
    const std::array<unsigned,3> x{{1,255,9}},y{{1,256,0}},z{{1,255,9}};
    if(!(x==z)||x==y||!(x<y)||y<x||x<z)return 14;
    const std::array<int,0> empty{};
    if(empty<empty||!(empty==empty))return 15;
    return 42;
}
