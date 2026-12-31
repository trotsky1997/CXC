// SPDX-License-Identifier: Apache-2.0
#include <string_view>
int main(){return static_cast<int>(std::string_view("abc").find("bc",0,2));}
