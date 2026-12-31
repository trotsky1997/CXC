// SPDX-License-Identifier: Apache-2.0
#include "driver/source_macro_prefix.h"
#include <string>
#include <cstddef>

namespace {
const char user[]="#define USER 9\n#include \"force.h\"\n";
bool equal(const std::string& text,const char* prefix,std::size_t n,const char* tail,std::size_t tail_n) {
    if(text.size()!=n+tail_n)return false;
    for(std::size_t i=0;i<n;++i)if(text[i]!=prefix[i])return false;
    for(std::size_t i=0;i<tail_n;++i)if(text[n+i]!=tail[i])return false;
    return true;
}
template<std::size_t N>
bool check(int level,bool optional,bool optimize_size,unsigned pic,unsigned pie,const char (&expected)[N]) {
    std::string tail(user,sizeof(user)-1);
    driver::prepend_source_macros(tail,level,optional,optimize_size,pic,pie);
    return equal(tail,expected,N-1,user,sizeof(user)-1);
}
}
int main() {
    if(!check(0,true,false,0,0,"#define __NO_INLINE__ 1\n"))return 1;
    if(!check(2,true,false,0,0,"#define __OPTIMIZE__ 1\n"))return 2;
    if(!check(2,false,true,1,1,
        "#define __PIE__ 1\n#define __pie__ 1\n#define __PIC__ 1\n#define __pic__ 1\n"
        "#define __OPTIMIZE_SIZE__ 1\n#define __NO_INLINE__ 1\n#define __OPTIMIZE__ 1\n"))return 3;
    if(!check(3,true,false,2,0,
        "#define __PIC__ 2\n#define __pic__ 2\n#define __OPTIMIZE__ 1\n"))return 4;
    if(!check(0,false,true,2,2,
        "#define __PIE__ 2\n#define __pie__ 2\n#define __PIC__ 2\n#define __pic__ 2\n"
        "#define __OPTIMIZE_SIZE__ 1\n#define __NO_INLINE__ 1\n"))return 5;
    if(!check(1,true,true,1,0,
        "#define __PIC__ 1\n#define __pic__ 1\n#define __OPTIMIZE_SIZE__ 1\n#define __OPTIMIZE__ 1\n"))return 6;
    const char binary[]={'x','\0',static_cast<char>(0xff),'y'};
    std::string counted(binary,sizeof(binary));
    const char prefix[]="#define __NO_INLINE__ 1\n";
    driver::prepend_source_macros(counted,0,true,false,0,0);
    if(!equal(counted,prefix,sizeof(prefix)-1,binary,sizeof(binary)))return 7;
    std::string empty;
    driver::prepend_source_macros(empty,1,true,false,0,0);
    const char optimized[]="#define __OPTIMIZE__ 1\n";
    if(!equal(empty,optimized,sizeof(optimized)-1,"",0))return 8;
    std::string unchanged(user,sizeof(user)-1);
    unsigned invalid=0;
    try {driver::prepend_source_macros(unchanged,0,true,false,3,0);}catch(const std::invalid_argument&){++invalid;}
    try {driver::prepend_source_macros(unchanged,0,true,false,0,3);}catch(const std::invalid_argument&){++invalid;}
    if(invalid!=2||!equal(unchanged,"",0,user,sizeof(user)-1))return 9;
    return 42;
}
