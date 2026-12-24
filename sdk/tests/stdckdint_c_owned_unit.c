/* SPDX-License-Identifier: Apache-2.0 */
#include <stdckdint.h>
_Static_assert(__STDC_VERSION_STDCKDINT_H__==202311L,"header version");
int main(void){
    int out=0,values[1]={0},index=0,a=20,b=22;
    if(ckd_add(&values[index++],a++,b++) || values[0]!=42 || index!=1 || a!=21 || b!=23)return 1;
    if(!ckd_add(&out,__INT_MAX__,1) || out!=-__INT_MAX__-1)return 2;
    if(ckd_sub(&out,0u,-1) || out!=1)return 3;
    unsigned int product=0;
    if(!ckd_mul(&product,~0u,2u) || product!=~0u-1)return 4;
    return 0;
}
