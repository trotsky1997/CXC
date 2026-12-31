// SPDX-License-Identifier: Apache-2.0
#include <map>
#include <string>
#include <utility>

struct Fixed {
    static inline int constructions=0;
    int value;
    Fixed():value(0){++constructions;}
    explicit Fixed(int v):value(v){if(v<0)throw v;++constructions;}
    Fixed(const Fixed&)=delete;
    Fixed(Fixed&&)=delete;
};
int main(){
    std::map<std::string,Fixed> items;
    std::string key="stable";
    auto first=items.try_emplace(key,23);
    if(!first.second || first.first->second.value!=23 || Fixed::constructions!=1)return 1;
    auto again=items.try_emplace(std::move(key),-9);
    if(again.second || again.first!=first.first || key!="stable" || Fixed::constructions!=1)return 2;
    if(!items.try_emplace("new").second || items.at("new").value!=0 || Fixed::constructions!=2)return 3;
    try{items.try_emplace("bad",-7);return 4;}catch(int code){if(code!=-7)return 5;}
    if(items.contains("bad") || items.size()!=2 || first.first->second.value!=23)return 6;
    std::map<int,std::string> labels;
    std::string payload="kept intact when key exists";
    labels.try_emplace(1,"first");
    auto duplicate=labels.try_emplace(1,std::move(payload));
    if(duplicate.second || payload!="kept intact when key exists" || duplicate.first->second!="first")return 7;
    return 42;
}
