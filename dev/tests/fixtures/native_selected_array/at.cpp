// SPDX-License-Identifier: Apache-2.0
#include <array>
#include <stdexcept>
int main(){
    std::array<int,2> a{{1,2}};
    a.at(0)=9;
    const auto& fixed=a;
    if(fixed.at(0)!=9 || fixed.at(1)!=2)return 1;
    try {(void)a.at(2);return 2;}catch(const std::out_of_range&){}
    try {(void)fixed.at(static_cast<std::size_t>(-1));return 3;}catch(const std::out_of_range&){}
    const std::array<int,0> empty{};
    try {(void)empty.at(0);return 4;}catch(const std::out_of_range&){}
    return 42;
}
