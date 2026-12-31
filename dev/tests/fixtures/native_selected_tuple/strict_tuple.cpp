// SPDX-License-Identifier: Apache-2.0
#include <tuple>
int main(){int x=42;auto t=std::tie(x);return std::get<0>(t);}
