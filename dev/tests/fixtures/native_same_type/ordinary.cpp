// SPDX-License-Identifier: Apache-2.0
#include <cx/same_type_patterns.hpp>
static_assert(cx::rt::is_same<int,int>::value);
static_assert(!cx::rt::is_same<int,unsigned>::value);
static_assert(!cx::rt::is_same<int,const int>::value);
static_assert(cx::rt::is_same<const int,const int>::value);
static_assert(cx::rt::is_same<int&,int&>::value);
static_assert(!cx::rt::is_same<int&,int&&>::value);
static_assert(cx::rt::is_same<int&&,int&&>::value);
static_assert(cx::rt::is_same<unsigned long,unsigned long>::value);
static_assert(!cx::rt::is_same<unsigned long,long>::value);
int main(){return 42;}
