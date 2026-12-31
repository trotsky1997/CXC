// SPDX-License-Identifier: Apache-2.0
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <cx/native_output.hpp>
// Exact shared real source identity from preprocessor/source_files.h.
#include "preprocess/source/file_identity.h"
int hashes=0,compares=0,collision_work=0,rehashes=0;
struct CountingHash{
    unsigned salt;
    std::size_t operator()(int x)const noexcept{++hashes;return (static_cast<unsigned>(x)+salt)&7u;}
};
struct CountingEqual{
    int marker;
    bool operator()(int a,int b)const noexcept{++compares;return a==b;}
};
struct Limit{int value;};
int live=0,created=0,destroyed=0,block_copy=0;
struct Item{
    int value;
    explicit Item(int v):value(v){++live;++created;}
    Item(const Item& x):value(x.value){if(block_copy==value)throw Limit{value};++live;++created;}
    ~Item()noexcept{--live;++destroyed;}
};
int main(int argc,char**){
    // Isolate the exception path from the allocation-counted ownership run.
    if(argc==2){
        std::unordered_map<int,int> values;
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
    static_assert(std::hash<int>{}(-1)==static_cast<std::size_t>(-1));
    static_assert(std::hash<unsigned>{}(42u)==42);
    {
        std::unordered_map<int,int,CountingHash,CountingEqual> m(0,CountingHash{3},CountingEqual{5});
        if(!m.empty()||m.bucket_count()!=0||m.begin()!=m.end())return 1;
        for(int i=0;i<64;++i){
            auto result=m.emplace(i,i+100);
            if(!result.second||result.first->first!=i||result.first->second!=i+100)return 2;
        }
        if(m.size()!=64||m.bucket_count()!=128||m.hash_function().salt!=3||m.key_eq().marker!=5)return 3;
        // Forced collisions are genuine equal-digest distinct keys.
        collision_work=compares;
        if(collision_work!=224||hashes!=64)return 4;
        auto* address=&*m.find(31);
        auto duplicate=m.emplace(31,999);
        if(duplicate.second||&*duplicate.first!=address||address->second!=131)return 5;
        int before_hash=hashes,before_equal=compares;
        m.reserve(256);++rehashes;
        if(m.bucket_count()!=512||hashes!=before_hash||compares!=before_equal)return 6;
        m.rehash(16);++rehashes;
        if(m.bucket_count()!=128||hashes!=before_hash||compares!=before_equal)return 7;
        if(&*m.find(31)!=address)return 8;
        for(int i=0;i<64;++i)if(m.find(i)->second!=i+100)return 9;
        int sum=0,count=0;
        const auto& readonly=m;
        for(auto it=readonly.begin();it!=readonly.end();++it){sum+=it->first;++count;}
        if(sum!=2016||count!=64)return 10;
        for(int i=0;i<16;++i)if(m.erase(i)!=1)return 11;
        if(m.erase(0)!=0||m.count(0)!=0||m.size()!=48)return 12;
        auto it=m.find(20);auto next=m.erase(it);
        if(m.contains(20)||m.size()!=47||next==m.end()||&*m.find(31)!=address)return 13;
        const auto old_buckets=m.bucket_count();
        try{m.reserve(1048577);return 14;}catch(const std::length_error& e){if(!e.what()[0])return 15;}
        if(m.bucket_count()!=old_buckets||m.size()!=47||&*m.find(31)!=address)return 16;
        std::unordered_map<int,int,CountingHash,CountingEqual> moved(std::move(m));
        if(!m.empty()||moved.size()!=47||&*moved.find(31)!=address||moved.hash_function().salt!=3)return 17;
        moved.erase(moved.begin(),moved.end());
        if(!moved.empty())return 18;
    }
    {
        FileIdentity one{7,10};
        FileIdentity two{(10ull*0x9E3779B97F4A7C15ull^7ull)^(11ull*0x9E3779B97F4A7C15ull),11};
        if(one==two||FileIdentityHash{}(one)!=FileIdentityHash{}(two))return 19;
        // Production pragma-once insert/count semantics with actual type.
        std::unordered_set<FileIdentity,FileIdentityHash> once_files;
        auto a=once_files.insert(one);auto b=once_files.insert(two);
        if(!a.second||!b.second||once_files.insert(one).second||once_files.count(one)!=1||once_files.size()!=2)return 20;
        const FileIdentity* saved=&*a.first;
        once_files.reserve(64);
        if(&*once_files.find(one)!=saved||once_files.erase(two)!=1||!once_files.contains(one))return 21;
        // Actual source_files by_identity pattern stores pointer values.
        int first=42,second=17;
        std::unordered_map<FileIdentity,int*,FileIdentityHash> by_identity;
        by_identity.emplace(one,&first);by_identity.emplace(two,&second);
        if(*by_identity.find(one)->second!=42||*by_identity.find(two)->second!=17)return 22;
    }
    {
        // Exact dependency_headers() dedup shape, no surrogate key id.
        std::unordered_set<std::string> seen;
        std::string path("dep.hpp"),other("other.hpp");
        auto a=seen.insert(path);if(!a.second||seen.insert(path).second||!seen.insert(other).second)return 23;
        const std::string* saved=&*a.first;seen.reserve(64);
        if(&*seen.find(path)!=saved||seen.count(other)!=1)return 24;
    }
    {
        std::unordered_map<std::string,std::string> digests;
        std::string key("name"),value("value");
        auto result=digests.emplace(key,value);
        if(!result.second||digests.emplace(key,value).second)return 25;
        auto defaulted=digests.try_emplace(std::string("other"));
        if(!defaulted.second||!defaulted.first->second.empty())return 26;
        defaulted.first->second=std::string("new");
        if(digests.try_emplace(key,value).second||digests.find(key)->second!="value"||
           defaulted.first->second!="new"||digests[key]!="value"||digests.size()!=2)return 27;
    }
    {
        Item one(1),two(2),seven(7);
        std::unordered_map<int,Item> source,destination;
        source.emplace(1,one);source.emplace(2,two);destination.emplace(7,seven);
        if(live!=6)return 28;
        auto* saved=&*destination.begin();
        const auto buckets=source.bucket_count();
        block_copy=2;
        try{source.emplace(3,two);return 29;}catch(const Limit& l){if(l.value!=2)return 30;}
        if(source.size()!=2||source.bucket_count()!=buckets||live!=6)return 31;
        try{destination=source;return 32;}catch(const Limit& l){if(l.value!=2)return 33;}
        if(live!=6||destination.size()!=1||&*destination.begin()!=saved||saved->second.value!=7)return 34;
        block_copy=0;destination=source;
        if(live!=7||destination.size()!=2||destination.find(2)->second.value!=2)return 35;
        destination.clear();if(live!=5)return 36;
    }
    if(live!=0||created!=9||destroyed!=9)return 37;
    auto& out=cx::native::standard_output();
    out.text("UNORDERED_WORK hash=").unsigned_decimal(hashes).text(" equal=").unsigned_decimal(compares)
       .text(" collisions=").unsigned_decimal(collision_work).text(" rehash_no_hash=").unsigned_decimal(rehashes)
       .text(" constructed=").unsigned_decimal(created).text(" destroyed=").unsigned_decimal(destroyed)
       .character('\n').flush();
    return out.good()?42:38;
}
