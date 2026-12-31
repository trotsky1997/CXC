// SPDX-License-Identifier: Apache-2.0
#include <cx/type_identity_patterns.hpp>
// The first argument does not deduce T. The second fixes actual unsigned int;
// the first signed argument is converted, not a conflicting deduction.
template<class T> int select(cx::rt::type_identity_t<T> a,T b){
    return a==0u && b==42u ? 42 : 1;
}
int main(){return select(0,42u);}
