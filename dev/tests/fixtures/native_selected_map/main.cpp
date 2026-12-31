// SPDX-License-Identifier: Apache-2.0
#include <map>
#include <string>
#include <cx/native_output.hpp>
int comparisons=0,peak=0,comparisons_total=0,checked_actions=0;
struct Counting {
    bool operator()(int a,int b)const noexcept{++comparisons;return a<b;}
};
int bounded(){
    ++checked_actions;comparisons_total+=comparisons;
    if(comparisons>peak)peak=comparisons;
    return comparisons<=16;
}
struct Limit{int value;};
int live=0,created=0,destroyed=0,block_copy=0;
struct Item{
    int value;
    explicit Item(int v):value(v){++live;++created;}
    Item(const Item& x):value(x.value){if(block_copy==value)throw Limit{value};++live;++created;}
    ~Item() noexcept{--live;++destroyed;}
};
struct Recursive {
    using Children=std::map<std::string,Recursive,std::less<>>;
    Children* children;
    Children::iterator previous;
    int payload;
};
int main(int argc,char**){
    // Isolate the exception path from the allocation-counted ownership run.
    if(argc==2){
        std::map<int,int> values;
        const auto& read=values;
        try { values.at(1); return 1; }
        catch(const std::out_of_range&) {}
        if(!values.empty())return 2;
        auto item=values.emplace(1,7);
        values.at(1)=42;
        if(read.at(1)!=42||&read.at(1)!=&item.first->second)return 3;
        try { read.at(2); return 4; }
        catch(const std::out_of_range&) {}
        return values.size()==1&&values.at(1)==42?42:5;
    }
    {
        std::map<int,int,Counting> m;
        if(!m.empty()||m.begin()!=m.end()||m.size()!=0)return 1;
        for(int k=0;k<64;++k){
            comparisons=0;
            auto result=m.emplace(k,k+100);
            if(!result.second||result.first->first!=k||!bounded())return 2;
        }
        comparisons=0;auto retained=m.find(31);if(!bounded()||retained==m.end())return 3;
        auto* address=&*retained;
        comparisons=0;auto duplicate=m.emplace(31,999);
        if(duplicate.second||&*duplicate.first!=address||duplicate.first->second!=131||!bounded())return 4;
        for(int k=0;k<64;++k){
            comparisons=0;auto found=m.find(k);if(found==m.end()||found->second!=k+100||!bounded())return 5;
        }
        int expected=0;
        const auto& readonly=m;
        for(auto it=readonly.begin();it!=readonly.end();++it){if(it->first!=expected++)return 6;}
        if(expected!=64)return 7;
        auto rev=readonly.end();
        for(int k=63;k>=0;--k){--rev;if(rev->first!=k)return 8;}
        if(rev!=readonly.begin())return 9;
        for(int k=0;k<64;k+=2){
            comparisons=0;if(m.erase(k)!=1||!bounded())return 10;
        }
        if(m.size()!=32||&*m.find(31)!=address||retained->second!=131)return 11;
        // A two-child removal must never relocate the successor value.
        auto next=m.find(33);auto* next_address=&*next;
        auto after=m.erase(retained);
        if(after->first!=33||&*after!=next_address||&*next!=next_address||m.size()!=31)return 12;
        if(m.erase(31)!=0||m.contains(31)||m.count(33)!=1)return 13;
        std::map<int,int,Counting> copy(m);
        if(copy.size()!=31||&*copy.find(33)==next_address)return 14;
        auto transferred=copy.find(33);auto* transfer_address=&*transferred;
        std::map<int,int,Counting> moved(std::move(copy));
        if(!copy.empty()||&*moved.find(33)!=transfer_address)return 15;
        moved.erase(moved.begin(),moved.end());
        if(!moved.empty())return 16;
        m.clear();if(!m.empty())return 17;
        if(peak==0||peak>16||comparisons_total==0)return 18;
    }
    {
        std::map<int,int> init{{3,30},{1,10}};
        std::map<int,int> inserted;
        inserted.insert(init.begin(),init.end());
        if(init.begin()->first!=1||inserted.size()!=2||inserted.find(3)->second!=30)return 33;
    }
    {
        std::map<std::string,int,std::less<>> keys;
        keys.emplace(std::string("delta"),4);
        keys.emplace(std::string("alpha"),1);
        keys.emplace(std::string("charlie"),3);
        auto* address=&*keys.find("delta");
        if(keys.begin()->first!="alpha"||keys.find("charlie")->second!=3||
           keys.find("absent")!=keys.end()||!keys.contains("delta")||&*keys.find("delta")!=address)return 19;
        keys["beta"]=2;keys["beta"]=22;
        if(keys.size()!=4||keys.find("beta")->second!=22||keys.erase("charlie")!=1)return 20;
    }
    {
        Recursive::Children children;
        children.emplace(std::string("root"),Recursive{nullptr,{},42});
        auto it=children.find("root");
        if(it==children.end()||it->second.payload!=42||it->second.children!=nullptr)return 21;
    }
    {
        Item one(1),two(2),seven(7);
        std::map<int,Item> source,destination;
        source.emplace(1,one);source.emplace(2,two);destination.emplace(7,seven);
        if(live!=6||source.size()!=2||destination.size()!=1)return 22;
        const auto* saved=&*destination.begin();
        block_copy=2;
        try{source.emplace(3,two);return 23;}catch(const Limit& l){if(l.value!=2)return 24;}
        if(source.size()!=2||live!=6)return 25;
        try{destination=source;return 26;}catch(const Limit& l){if(l.value!=2)return 27;}
        if(live!=6||destination.size()!=1||&*destination.begin()!=saved||saved->second.value!=7)return 28;
        block_copy=0;
        destination=source;
        if(live!=7||destination.size()!=2||destination.find(2)->second.value!=2)return 29;
        destination.clear();if(live!=5)return 30;
    }
    if(live!=0||created!=destroyed||created!=9)return 31;
    auto& out=cx::native::standard_output();
    out.text("MAP_WORK actions=").unsigned_decimal(checked_actions)
        .text(" comparisons=").unsigned_decimal(comparisons_total)
        .text(" peak=").unsigned_decimal(peak).text(" constructed=")
        .unsigned_decimal(created).text(" destroyed=").unsigned_decimal(destroyed)
        .character('\n').flush();
    return out.good()?42:32;
}
