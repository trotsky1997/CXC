// SPDX-License-Identifier: Apache-2.0
#include <cx/bool_selector_patterns.hpp>
using Default=cx::rt::enable_if_t<true>;
using A=cx::rt::enable_if_t<true,int>;
using B=cx::rt::conditional_t<true,unsigned int,int>;
using C=cx::rt::conditional_t<false,int,bool>;
using D=cx::rt::conditional_t<false,bool,unsigned int>;
int main() {
    A a=42;B b=7u;C c=true;D d=4u;
    if(a!=42||b!=7u||!c||d!=4u)return 1;
    return 42;
}
