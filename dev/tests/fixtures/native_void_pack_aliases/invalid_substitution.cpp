// SPDX-License-Identifier: Apache-2.0
#include <cx/type_identity_patterns.hpp>
template<class T> cx::rt::void_t<typename T::absent> only(T){}
struct Missing {};
int main(){only(Missing{});return 42;}
