// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
struct Item {};
int main(){Item a[1]{};return std::count(a,a+1,42);}
