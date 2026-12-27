// SPDX-License-Identifier: Apache-2.0
#include <string_view>
static_assert(std::string_view("ababa").find("aba",1)==0,"wrong first matching position");
int main(){return 42;}
