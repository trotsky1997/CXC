// SPDX-License-Identifier: Apache-2.0
#include <new>
#include <cx/json_profile.hpp>

int main() {
    const auto raw=R"({"z":5,"a":[1,2],"y":3,"b":1,"c":2,"d":{"v":"hi"}})";
    auto ordered=nlohmann::ordered_json::parse(raw);
    auto copy=ordered;
    if(copy.size()!=6 || copy.at("y").get<int>()!=3)return 1;
    std::string keys;
    for(auto &[key,value]:ordered.items())keys+=key;
    if(keys!="zaybcd")return 2;
    if(nlohmann::json(ordered)!=nlohmann::json::parse(raw))return 3;
    copy.at("b")=42;
    if(ordered.at("b").get<int>()!=1)return 4;
    try {
        auto broken=nlohmann::ordered_json::parse("{");
        (void)broken;
        return 5;
    } catch(const nlohmann::ordered_json::parse_error&) {}
    return 42;
}
