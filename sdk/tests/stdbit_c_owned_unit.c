/* SPDX-License-Identifier: Apache-2.0 */
#include <stdbit.h>
_Static_assert(__STDC_VERSION_STDBIT_H__==202311L,"header version");
int main(void){
    unsigned int value=8u;
    if(stdc_first_trailing_one(value++)!=4 || value!=9u)return 1;
    if(stdc_leading_zeros_ui(0)!=sizeof(unsigned int)*__CHAR_BIT__)return 2;
    if(stdc_first_leading_zero_uc((unsigned char)0xff)!=0)return 3;
    if(stdc_count_ones((unsigned char)0xf0)!=4)return 4;
    if(stdc_bit_floor(99u)!=64u || stdc_bit_ceil(99u)!=128u)return 5;
    return 0;
}
