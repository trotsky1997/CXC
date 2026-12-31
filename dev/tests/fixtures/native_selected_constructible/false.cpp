// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
struct Deleted { Deleted()=delete; };
static_assert(std::is_default_constructible<Deleted>::value);
int main(){return 0;}
