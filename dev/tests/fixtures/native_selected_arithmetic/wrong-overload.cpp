// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
template<class T,typename std::enable_if<std::is_floating_point<T>::value,int>::type=0>
int number_value(T value){return static_cast<int>(value);}
int main(){return number_value(42);}
