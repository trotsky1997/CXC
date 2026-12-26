// SPDX-License-Identifier: Apache-2.0
#include <forward_list>
struct X { ~X() noexcept(false) {} }; int main(){std::forward_list<X> bad;return 0;}
