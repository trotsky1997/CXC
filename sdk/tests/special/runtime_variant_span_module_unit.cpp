// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    std::array<int,3> values{1,2,3};
    std::span<int,3> view(values);
    view.subspan<1,2>()[0]=7;
    std::variant<int,long> value(std::in_place_index<1>,4L);
    auto result=std::visit([](auto n)->int{return int(n)*2;},value);
    if(result!=8 || values[1]!=7 || std::get<1>(value)!=4)return 1;
    if(std::hypot(3.0,4.0)!=5.0 || std::pow(-2.0,3.0)!=-8.0)return 2;
    if(std::asin(0.0)!=0.0 || std::acos(1.0)!=0.0 || std::atan(0.0)!=0.0)return 3;
    return 0;
}
