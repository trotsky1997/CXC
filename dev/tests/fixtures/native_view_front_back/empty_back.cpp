// SPDX-License-Identifier: Apache-2.0
#include <string_view>
static_assert(std::string_view{}.back()=='x',"empty view has no last byte");
int main(){return 42;}
