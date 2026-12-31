// SPDX-License-Identifier: Apache-2.0
#include <set>
#include <type_traits>
#include <filesystem>
#include <cx/native_output.hpp>

int comparisons=0,peak=0,work=0,actions=0;
struct CountingString {
    bool operator()(const std::string& a,const std::string& b)const{
        ++comparisons;return a<b;
    }
};
bool measured(){++actions;work+=comparisons;if(comparisons>peak)peak=comparisons;return comparisons<=16;}
std::string key(int n){char text[]={'k',char('0'+n/10),char('0'+n%10),'\0'};return std::string(text);}
struct Direction {
    bool reverse;
    bool operator()(int a,int b)const noexcept{return reverse?a>b:a<b;}
};
struct Failure{int value;};
int live=0,constructed=0,destroyed=0,block_copy=0;
struct Item {
    int value;
    explicit Item(int n):value(n){++live;++constructed;}
    Item(const Item& other):value(other.value){
        if(block_copy==value)throw Failure{value};
        ++live;++constructed;
    }
    ~Item()noexcept{--live;++destroyed;}
};
struct ItemLess {bool operator()(const Item& a,const Item& b)const noexcept{return a.value<b.value;}};
static_assert(std::is_same<std::set<int>::iterator,std::set<int>::const_iterator>::value);
static_assert(std::is_same<std::set<int>::reference,const int&>::value);
int main(){
    {
        std::set<std::string,CountingString> keys;
        if(!keys.empty()||keys.begin()!=keys.end())return 1;
        for(int k=0;k<64;++k){
            comparisons=0;auto row=keys.insert(key(k));
            if(!row.second||*row.first!=key(k)||!measured())return 2;
        }
        const auto k31=key(31);comparisons=0;auto retained=keys.find(k31);
        if(retained==keys.end()||!measured())return 3;
        const auto* saved=&*retained;comparisons=0;
        auto dup=keys.insert(k31);
        if(dup.second||&*dup.first!=saved||!measured())return 4;
        for(int k=0;k<64;++k){
            comparisons=0;auto found=keys.find(key(k));
            if(found==keys.end()||*found!=key(k)||!measured())return 5;
        }
        int expected=0;for(const auto& value:keys)if(value!=key(expected++))return 6;
        auto rev=keys.end();for(int k=63;k>=0;--k){--rev;if(*rev!=key(k))return 7;}
        if(expected!=64||rev!=keys.begin())return 8;
        comparisons=0;auto lower=keys.lower_bound(k31);if(lower!=retained||!measured())return 9;
        comparisons=0;auto upper=keys.upper_bound(k31);if(*upper!=key(32)||!measured())return 10;
        const auto* next=&*upper;auto successor=keys.erase(retained);
        if(successor!=upper||&*successor!=next||keys.contains(k31)||keys.size()!=63)return 11;
        for(int k=0;k<64;k+=2){comparisons=0;if(keys.erase(key(k))!=1||!measured())return 12;}
        if(keys.size()!=31||keys.count(k31)||keys.find("absent")!=keys.end())return 13;
        std::set<std::string,CountingString> copy(keys);
        if(copy!=keys||&*copy.begin()==&*keys.begin())return 14;
        const auto* moved_address=&*copy.begin();
        std::set<std::string,CountingString> moved(std::move(copy));
        if(!copy.empty()||moved!=keys||&*moved.begin()!=moved_address)return 15;
        moved.erase(moved.begin(),moved.end());if(!moved.empty())return 16;
        std::set<std::string> init{"entry","cwd","steps","cwd"};
        if(init.size()!=3||!init.contains("cwd")||*init.begin()!="cwd")return 17;
        std::set<std::string> assigned(init.begin(),init.end());assigned={"entry","output"};
        if(assigned.size()!=2||assigned.contains("cwd")||!assigned.contains("output"))return 18;
        assigned.emplace("memory");if(assigned.size()!=3)return 19;
    }
    {
        Direction desc{true};
        std::set<int,Direction> descending({1,3,2,2},desc);
        if(descending.size()!=3||*descending.begin()!=3||!descending.key_comp().reverse||
           *descending.lower_bound(2)!=2||*descending.upper_bound(2)!=1)return 20;
        std::set<int,Direction> copy(descending);
        if(copy!=descending||!copy.key_comp().reverse)return 21;
        std::set<int> a{1,2},b{1,3};if(!(a<b)||b<a||a==b)return 22;
    }
    {
        namespace fs=std::filesystem;
        std::set<fs::path> paths{fs::path("/a//b"),fs::path("/a/b"),fs::path("/a/c")};
        if(paths.size()!=2||!paths.contains(fs::path("/a/b"))||*paths.begin()!=fs::path("/a/b"))return 23;
    }
    {
        Item one(1),two(2),seven(7);
        std::set<Item,ItemLess> source,destination;
        source.insert(one);source.insert(two);destination.insert(seven);
        if(live!=6||source.size()!=2||destination.size()!=1)return 24;
        auto* saved=&*destination.begin();
        block_copy=7;
        try{source.insert(seven);return 25;}catch(const Failure& f){if(f.value!=7)return 26;}
        if(source.size()!=2||live!=6)return 27;
        block_copy=2;
        try{destination=source;return 28;}catch(const Failure& f){if(f.value!=2)return 29;}
        if(live!=6||destination.size()!=1||&*destination.begin()!=saved||saved->value!=7)return 30;
        block_copy=0;destination=source;
        if(live!=7||destination.size()!=2||destination.find(two)->value!=2)return 31;
        destination.clear();if(live!=5)return 32;
    }
    if(live||constructed!=destroyed||constructed!=9||!actions||!work||peak>16)return 33;
    auto& out=cx::native::standard_output();
    out.text("SET_WORK actions=").unsigned_decimal(actions).text(" comparisons=").unsigned_decimal(work)
        .text(" peak=").unsigned_decimal(peak).text(" constructed=").unsigned_decimal(constructed)
        .text(" destroyed=").unsigned_decimal(destroyed).character('\n').flush();
    return out.good()?42:34;
}
