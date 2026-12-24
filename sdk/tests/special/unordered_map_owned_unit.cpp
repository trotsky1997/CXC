// SPDX-License-Identifier: Apache-2.0
#include <unordered_map>
#include <string>
#include <string_view>
#include <memory>
#include <type_traits>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::string_view_literals;
struct Immovable{
    inline static int live=0;int value;
    explicit Immovable(int n):value(n){++live;}
    Immovable(const Immovable&)=delete;Immovable(Immovable&&)=delete;
    ~Immovable(){--live;}
};
struct Transparent{
    using is_transparent=void;
    std::size_t operator()(std::string_view text)const noexcept{return std::hash<std::string_view>{}(text);}
};
struct Stateful{
    int salt;
    explicit Stateful(int n):salt(n){}
    std::size_t operator()(int n)const noexcept{return std::hash<int>{}(n^salt);}
};
static_assert(!std::is_copy_constructible_v<std::unordered_map<int,Immovable>>);
int main(){
    std::unordered_map<int,int> values;
    values.max_load_factor(0.5f);values.reserve(16);
    auto first=values.try_emplace(1,11);
    expect(first.second && first.first->second==11);
    auto stable=first.first;
    int* reference=std::addressof(stable->second);
    values.try_emplace(2,22);
    expect(stable->second==11 && values.size()==2);
    auto duplicate=values.try_emplace(1,99);
    expect(!duplicate.second && duplicate.first->second==11);
    values.rehash(values.bucket_count()*2);
    expect(*reference==11 && std::addressof(values.find(1)->second)==reference);
    stable=values.find(1);
    expect(values.erase(2)==1 && stable->second==11 && values.erase(2)==0);
    auto assigned=values.insert_or_assign(1,13);
    expect(!assigned.second && values.at(1)==13);
    values[3]=33;
    auto range=values.equal_range(3);
    expect(range.first!=values.end() && range.first->second==33);
    auto after=range.first;++after;expect(after==range.second);
    std::size_t total=0;
    for(std::size_t bucket=0;bucket<values.bucket_count();++bucket){
        std::size_t local=0;for(auto it=values.begin(bucket);it!=values.end(bucket);++it)++local;
        expect(local==values.bucket_size(bucket));total+=local;
    }
    expect(total==values.size() && values.load_factor()<=values.max_load_factor());
    auto across=values.find(1);
    std::unordered_map<int,int> other{{9,99}};
    values.swap(other);
    expect(across->second==13 && other.at(1)==13);
    auto moved=std::move(other);
    expect(other.empty() && across->second==13 && moved.contains(3));
    auto copy=moved;
    expect(copy==moved);
    expect(std::erase_if(copy,[](const auto& value){return value.first==3;})==1);
    std::unordered_map<int,std::unique_ptr<int>> owners;
    auto original=std::unique_ptr<int>(new int(7));
    owners.try_emplace(1,std::move(original));
    auto untouched=std::unique_ptr<int>(new int(9));
    auto failed=owners.try_emplace(1,std::move(untouched));
    expect(!original && !failed.second && untouched && *untouched==9 && *owners.at(1)==7);
    {
        std::unordered_map<int,Immovable> nodes;
        nodes.try_emplace(1,17);auto* fixed=std::addressof(nodes.at(1));
        nodes.try_emplace(1,99);
        expect(Immovable::live==1 && fixed->value==17);
        nodes.try_emplace(2,23);nodes.rehash(64);
        expect(Immovable::live==2 && std::addressof(nodes.at(1))==fixed);
        auto transfer=std::move(nodes);
        expect(nodes.empty() && fixed->value==17 && transfer.size()==2);
        transfer.clear();expect(Immovable::live==0);
    }
    std::unordered_map<std::string,int> text;
    text.try_emplace(std::string("alpha"),1);
    expect(text.at("alpha")==1 && text.contains("alpha"));
    std::unordered_map<std::string,int,Transparent,std::equal_to<>> transparent;
    transparent.try_emplace(std::string("beta"),2);
    expect(transparent.find("beta"sv)!=transparent.end() && transparent.contains("beta"sv));
    expect(transparent.erase("beta"sv)==1);
    std::unordered_map<int,int,Stateful> stateful(4,Stateful(17));
    stateful.max_load_factor(0.5f);stateful={{1,2},{3,4}};
    expect(stateful.hash_function().salt==17 && stateful.max_load_factor()==0.5f && stateful.at(3)==4);
    return finish();
}
