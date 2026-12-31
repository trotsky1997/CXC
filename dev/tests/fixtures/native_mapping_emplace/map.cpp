// SPDX-License-Identifier: Apache-2.0
#include <map>
#include <string>
#include <string_view>
int active;
bool blocked;
struct Key {
    int n;
    explicit Key(int value):n(value) {++active;}
    Key(const Key&)=delete;
    Key(Key&&)=delete;
    ~Key() noexcept {--active;}
};
struct Compare {
    bool operator()(const Key& a,const Key& b) const {
        if(blocked)throw 55;
        return a.n<b.n;
    }
};
int main() {
    std::map<std::string,std::string> data;
    char bytes[]="a\0bc";
    std::string_view key(bytes,3),value(bytes+2,2);
    auto first=data.emplace(key,value);
    if(!first.second || first.first->first.size()!=3 || first.first->second!="bc")return 1;
    auto same=data.emplace_hint(data.end(),key,std::string_view("different"));
    bytes[0]='z';
    if(same!=first.first || same->second!="bc" || same->first[0]!='a')return 2;
    {
        std::map<Key,int,Compare> rows;
        auto item=rows.emplace(1,100);
        if(!item.second || active!=1)return 3;
        auto dupe=rows.emplace(1,200);
        if(dupe.second || dupe.first->second!=100 || active!=1)return 4;
        blocked=true;
        try{rows.emplace_hint(rows.end(),2,200);return 5;}
        catch(int code){if(code!=55 || active!=1 || rows.size()!=1)return 6;}
        blocked=false;
        if(rows.emplace_hint(rows.end(),2,200)->second!=200 || active!=2)return 7;
    }
    return active==0?42:8;
}
