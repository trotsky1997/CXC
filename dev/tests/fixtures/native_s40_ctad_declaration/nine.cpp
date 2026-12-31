// SPDX-License-Identifier: Apache-2.0
#include <tuple>

struct Record { unsigned id; int value; };
template<class T> concept HasSize=requires { std::tuple_size<T>::value; };
static_assert(!HasSize<const Record>);
static_assert(std::tuple_size_v<const volatile std::tuple<int,int>> == 2);
int main() {
    const Record record{3,4};
    const auto& [id,data]=record;
    if(id!=3||data!=4)return 4;
    std::tuple<int,int,int,int,int,int,int,int,int> zero;
    if (std::get<0>(zero)!=0 || std::get<8>(zero)!=0) return 1;
    const unsigned first=7;
    int last=35;
    auto key=std::tuple(first,1,2,3,4,5,6,7,last);
    static_assert(__is_same(decltype(key),std::tuple<unsigned,int,int,int,int,int,int,int,int>));
    static_assert(std::tuple_size_v<decltype(key)> == 9);
    last=36;
    auto next=std::tuple(first,1,2,3,4,5,6,7,last);
    if (!(key<next) || next<key || key==next) return 2;
    auto copy=std::tuple(key);
    static_assert(__is_same(decltype(key),decltype(copy)));
    std::get<8>(copy)=36;
    if (!(copy==next)) return 3;
    return std::get<0>(key)+std::get<8>(key);
}
