// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
std::tuple<int,int> transformed_tuple(std::tuple<int,int> value){
    std::get<1>(value)=39;return value;
}
int modify_tuple(std::tuple<int,int>& value,const std::tuple<int,int>& from){
    std::get<0>(value)=std::get<1>(from)+3;return std::get<0>(value);
}
