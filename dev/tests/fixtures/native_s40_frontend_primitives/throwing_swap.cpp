// SPDX-License-Identifier: Apache-2.0
#include <utility>
struct Throwing {
    Throwing()=default;
    Throwing(Throwing&&) noexcept(false) {}
    Throwing& operator=(Throwing&&) noexcept=default;
};
void rejected(Throwing& a,Throwing& b){std::swap(a,b);}
