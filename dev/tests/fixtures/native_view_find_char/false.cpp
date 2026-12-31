// SPDX-License-Identifier: Apache-2.0
#include <string_view>
static_assert(std::string_view("a\nb").find('\n')==2,"wrong first index");
int main(){return 42;}
