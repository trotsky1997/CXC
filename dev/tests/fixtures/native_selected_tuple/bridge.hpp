// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <tuple>
std::tuple<int,int> transformed_tuple(std::tuple<int,int> value);
int modify_tuple(std::tuple<int,int>& value,const std::tuple<int,int>& from);
