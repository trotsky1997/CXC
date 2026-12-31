// SPDX-License-Identifier: Apache-2.0
#include <unordered_map>
#include <map>
#include <string>
#include <utility>

int alive,constructions;
struct Bucket {
    int value;
    Bucket(int n,int& use,std::string&& data):value(n) {
        ++constructions;
        if(n<0)throw 41;
        use+=n;
        data.clear();
        ++alive;
    }
    Bucket(Bucket&&)=delete;
    Bucket(const Bucket&)=delete;
    ~Bucket()noexcept{--alive;}
};
template<class Table>
bool verify() {
    Table table;
    int used=0;
    std::string key="apple",value="first";
    auto first=table.try_emplace(std::move(key),5,used,std::move(value));
    if(!first.second || first.first->second.value!=5 || used!=5 || !value.empty() || alive!=1)return false;
    std::string repeated="apple",unused="untouched";
    auto old=constructions;
    auto same=table.try_emplace(std::move(repeated),-1,used,std::move(unused));
    if(same.second || same.first!=first.first || constructions!=old || used!=5 ||
       unused!="untouched" || repeated!="apple")return false;
    const std::string other="banana";
    try { table.try_emplace(other,-2,used,std::move(unused));return false; }
    catch(int e){ if(e!=41 || table.size()!=1 || alive!=1 || unused!="untouched")return false; }
    auto second=table.try_emplace(other,9,used,std::move(unused));
    return second.second && table.size()==2 && used==14 && alive==2;
}
int main() {
    if(!verify<std::map<std::string,Bucket>>() || alive)return 1;
    if(!verify<std::unordered_map<std::string,Bucket>>() || alive)return 2;
    return constructions==6?42:3;
}
