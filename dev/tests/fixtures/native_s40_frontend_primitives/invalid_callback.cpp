// SPDX-License-Identifier: Apache-2.0
#include <functional>
struct Mutable {
    std::string operator()(const int*) {return "mutable";}
};
int main(){
    std::function<std::string(const int*)> bad=Mutable{};
    return !bad;
}
