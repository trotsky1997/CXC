// SPDX-License-Identifier: Apache-2.0
#include <cx/bool_selector_patterns.hpp>
using Absent=cx::rt::enable_if_t<false,int>;
int main(){return 42;}
