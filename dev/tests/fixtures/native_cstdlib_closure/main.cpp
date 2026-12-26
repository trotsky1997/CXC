// SPDX-License-Identifier: Apache-2.0
#include <cx/freestanding_cstdlib.hpp>
#include <cx/errno.hpp>

static bool same(const char* a,const char* b) noexcept {
    unsigned i=0;
    while(a[i]&&a[i]==b[i])++i;
    return a[i]==b[i];
}
static bool generated(const char* s) noexcept {
    const char prefix[]="base/owned-";
    for(unsigned i=0;i<11;++i)if(s[i]!=prefix[i])return false;
    for(unsigned i=11;i<17;++i) {
        const char c=s[i];
        if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return false;
    }
    return s[17]==0;
}

int main() {
    char one[]="base/owned-XXXXXX",two[]="base/owned-XXXXXX";
    if(mkdtemp(one)!=one || !generated(one))return 1;
    if(mkdtemp(two)!=two || !generated(two) || same(one,two))return 2;
    char bad[]="base/bad-XXXXX";
    if(mkdtemp(bad)!=nullptr || *cx_errno_location()!=CX_EINVAL || !same(bad,"base/bad-XXXXX"))return 3;
    char missing[]="missing/owned-XXXXXX";
    if(mkdtemp(missing)!=nullptr || *cx_errno_location()!=CX_ENOENT || !same(missing,"missing/owned-XXXXXX"))return 4;
    if(mkdtemp(nullptr)!=nullptr || *cx_errno_location()!=CX_EINVAL)return 5;

    auto* bytes=static_cast<unsigned char*>(std::calloc(4,2));
    if(!bytes)return 6;
    for(unsigned i=0;i<8;++i)if(bytes[i])return 7;
    bytes[0]=42;bytes[7]=17;
    auto* resized=static_cast<unsigned char*>(std::realloc(bytes,16));
    if(!resized){std::free(bytes);return 8;}
    if(resized[0]!=42 || resized[7]!=17)return 9;
    std::free(resized);
    void* aligned=std::aligned_alloc(16,32);
    if(!aligned || (reinterpret_cast<__UINTPTR_TYPE__>(aligned)&15)!=0)return 10;
    std::free(aligned);
    if(std::aligned_alloc(3,12)!=nullptr || std::calloc(static_cast<__SIZE_TYPE__>(-1),2)!=nullptr)return 11;
    void* empty=std::malloc(0);
    std::free(empty);std::free(nullptr);

    char* end=nullptr;
    const char input[]=" -42x";
    *cx_errno_location()=0;
    if(std::strtol(input,&end,10)!=-42 || end!=input+4 || *end!='x' || *cx_errno_location()!=0)return 12;
    const char overflow[]="9223372036854775808";
    if(std::strtoll(overflow,&end,10)!=__LONG_LONG_MAX__ || *end!=0 || *cx_errno_location()!=CX_ERANGE)return 13;
    *cx_errno_location()=0;
    if(std::strtoul("0x2a",&end,0)!=42 || *end || *cx_errno_location()!=0 || std::atoi("42")!=42)return 14;
    return 42;
}
