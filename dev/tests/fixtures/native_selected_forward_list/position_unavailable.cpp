// SPDX-License-Identifier: Apache-2.0
#include <forward_list>
int main(){std::forward_list<int> a;a.emplace_after(a.before_begin(),1);return 0;}
