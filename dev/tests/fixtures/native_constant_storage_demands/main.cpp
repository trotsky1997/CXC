// SPDX-License-Identifier: Apache-2.0
#include <cx/value_identity_patterns.hpp>
using Constant = cx::rt::integral_constant<int,4>;
// The first and second variants test independent ordering of a real storage
// demand relative to the same type-only bound. Neither main re-takes address.
#if CASE == 1
const int* observed=&Constant::value;
using Bound=int[Constant::value];
#elif CASE == 2
using Bound=int[Constant::value];
const int* observed=&Constant::value;
#elif CASE == 3
using Bound=int[Constant::value];
const int& observed=Constant::value;
#elif CASE == 4
using Bound=int[Constant::value];
template const int cx::rt::integral_constant<int,4>::value;
#elif CASE == 5
// Address use within the constant expression itself is not a direct value
// read and must retain the actual designated object.
using Bound=int[(&Constant::value!=nullptr)?4:1];
#else
#error invalid physical demand control
#endif
int main(){
    Bound local{1,2,3,4};
    if(local[3]!=4)return 1;
#if CASE == 1 || CASE == 2
    if(!observed||*observed!=4)return 2;
#elif CASE == 3
    if(observed!=4)return 3;
#endif
    return 42;
}
