// SPDX-License-Identifier: Apache-2.0
#include <cx/type_identity_patterns.hpp>
// Each concrete alias has a separately matched actual type argument pack.
using Empty=cx::rt::void_t<>;
using One=cx::rt::void_t<int>;
using Multiple=cx::rt::void_t<int,bool,unsigned int>;
int main(){return 42;}
