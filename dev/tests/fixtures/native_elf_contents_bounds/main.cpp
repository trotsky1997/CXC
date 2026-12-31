// SPDX-License-Identifier: Apache-2.0
#include "native/object/elf_contents_bounds.h"
#include "support/cfg_switch_range.h"

using native::object::elf_string_start;
using native::object::elf_definition_end;
using native::object::elf_string_limit;

int main(){
    const uint64_t v[]={0,1,2147483647UL,4294967295UL,4294967296UL,
                        9223372036854775807UL,9223372036854775808UL,18446744073709551615UL};
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<8;++j){
        const uint64_t lo=i<j?v[i]:v[j],hi=i<j?v[j]:v[i];
        if(elf_string_start(v[i],v[j])!=hi||elf_definition_end(v[i],v[j])!=lo||
           opt::detail::cfg_switch_max(v[i],v[j])!=hi||opt::detail::cfg_switch_min(v[i],v[j])!=lo)return 1;
    }
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<8;++j)
    for(unsigned k=0;k<8;++k)for(unsigned l=0;l<8;++l){
        // Independent sorted indices determine the endpoint.
        unsigned m=i;if(j<m)m=j;if(k<m)m=k;if(l<m)m=l;
        if(elf_string_limit(v[i],v[j],v[k],v[l])!=v[m])return 2;
    }
    uint64_t low=18446744073709551615UL,high=0;
    for(unsigned i=0;i<8;++i){
        low=opt::detail::cfg_switch_min(low,v[i]);
        high=opt::detail::cfg_switch_max(high,v[i]);
        if(low!=0||high!=v[i])return 3;
    }
    if(elf_string_start(4,2)!=4||elf_string_start(2,4)!=4||
       elf_definition_end(17,13)!=13||
       elf_string_limit(18446744073709551615UL,14,10,18446744073709551615UL)!=10)return 4;
    return 42;
}
