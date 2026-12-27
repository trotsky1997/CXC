// SPDX-License-Identifier: Apache-2.0
#include <string_view>
static_assert(std::string_view("ab").starts_with("abc"),"wrong longer prefix");
int main(){return 42;}
