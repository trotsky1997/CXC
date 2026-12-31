// SPDX-License-Identifier: Apache-2.0
#include <string_view>
static_assert(std::string_view{}.front()=='x',"empty view has no first byte");
int main(){return 42;}
