// SPDX-License-Identifier: Apache-2.0
#include <cx/json_profile.hpp>
#include <map>
#include <set>

int main() {
    using Json = nlohmann::json;
    const std::string name("p\0q", 3);
    const std::map<std::string,std::string> metadata{{"name", name}, {"value", "v"}};
    const std::set<std::string> exports{"a", "z"};
    Json record = metadata;
    Json names = exports;
    if (!record.is_object() || record.at("name") != name || record.at("value") != "v") return 1;
    if (!names.is_array() || names.size() != 2 || names.at(0) != "a" || names.at(1) != "z") return 2;
    std::string assigned;
    assigned = record.at("name");
    if (assigned != name) return 3;
    record.at("name") = "new";
    if (assigned != name || metadata.at("name") != name) return 4;
    try { assigned = names; return 5; }
    catch (const Json::type_error&) { if (assigned != name) return 6; }
    const std::vector<unsigned> small{0u, 0xffffffffu};
    const std::vector<unsigned long> large{19ul, 0xfffffffffffffffful};
    const Json first = small;
    const Json second = large;
    if (first.at(0).get<unsigned>() != 0 || first.at(1).get<unsigned>() != 0xffffffffu) return 7;
    if (second.at(0).get<unsigned long>() != 19 || second.at(1).get<unsigned long>() != 0xfffffffffffffffful)
        return 8;
    return 42;
}
