// SPDX-License-Identifier: Apache-2.0
#include <cx/value_identity_patterns.hpp>
using Value=typename cx::rt::integral_constant<int,42>::value_type;
using Self=typename cx::rt::integral_constant<int,7>::type::value_type;
using Boolean=typename cx::rt::bool_constant<true>::value_type;
using True=typename cx::rt::true_type::value_type;
using False=typename cx::rt::false_type::value_type;
// Compile-time constant uses: actual selected member substitution determines
// each real array's bounded scalar type. No runtime access to static/member.
using Four=int[cx::rt::integral_constant<int,4>::value];
using Two=int[cx::rt::true_type::value+1];
using One=int[cx::rt::false_type::value+1];
int main(){
    Value x=42;Self y=7;Boolean b=true;True t=true;False f=false;
    Four a{1,2,3,4};Two c{5,6};One e{7};
    if(x!=42||y!=7||!b||!t||f||a[3]!=4||c[1]!=6||e[0]!=7)return 1;
    return 42;
}
