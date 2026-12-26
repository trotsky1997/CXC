// SPDX-License-Identifier: Apache-2.0
#include <cstring>
int main(){
    char lhs[]={'a','b','c',0};
    char rhs[]={'a','b','d',0};
    if(std::strcmp(lhs,rhs)>=0)return 1;
    rhs[2]='c';
    if(std::strcmp(lhs,rhs)!=0||std::strlen(rhs)!=3)return 2;
    return 42;
}
