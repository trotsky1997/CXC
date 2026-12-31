// SPDX-License-Identifier: Apache-2.0
#include <tuple>
bool compare(int a,int b,const int* p,const int* q){
    return std::tie(a,b)==std::tie(b,a)&&p==q;
}
