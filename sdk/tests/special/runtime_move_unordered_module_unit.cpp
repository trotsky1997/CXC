// SPDX-License-Identifier: Apache-2.0
import std;
using namespace std::string_view_literals;
int main(){
    std::move_only_function<int(int)> callback=[value=std::unique_ptr<int>(new int(3))](int n){return *value+n;};
    std::unordered_map<std::string,int> counts;
    counts.try_emplace(std::string("CX"),callback(4));
    std::unordered_set<std::string_view> names{"CX"sv,"SDK"sv};
    auto moved=std::move(callback);
    if(callback || moved(5)!=8 || counts.at("CX")!=7 || !names.contains("SDK"sv))return 1;
    return 0;
}
