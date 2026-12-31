// SPDX-License-Identifier: Apache-2.0
#include <string_view>
static_assert(std::string_view("a\nb\n").rfind('\n')==1,"wrong last index");
int main(){return 42;}
