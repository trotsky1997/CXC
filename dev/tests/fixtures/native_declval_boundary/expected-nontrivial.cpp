// SPDX-License-Identifier: Apache-2.0
#include <expected>
struct Bad{~Bad(){}};
std::expected<Bad,int> rejected;
int main(){return 42;}
