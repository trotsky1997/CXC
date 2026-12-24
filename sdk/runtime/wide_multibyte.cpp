// SPDX-License-Identifier: Apache-2.0
#include "include/cx/wide_multibyte.hpp"
#include "include/cx/uchar.hpp"
#include "mbcodec.hpp"
using namespace cx::detail::mb;
extern "C" int mbsinit(const mbstate_t* state) noexcept {return !state || initial(*state);}
extern "C" usize mbrtowc(wchar_t* out,const char* source,usize size,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    if(!state)state=&internal;
    if(!source) {source="";size=1;out=nullptr;}
    unsigned scalar=0;auto used=decode(scalar,source,size,state);
    if(used==invalid || used==incomplete)return used;
    if constexpr(sizeof(wchar_t)==2)if(scalar>0xffff)return fail(state);
    if(out)*out=static_cast<wchar_t>(scalar);
    return scalar?used:0;
}
extern "C" usize mbrlen(const char* source,usize size,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    return mbrtowc(nullptr,source,size,state?state:&internal);
}
extern "C" usize wcrtomb(char* out,wchar_t value,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    if(!state)state=&internal;
    char scratch[4];
    if(!out) {out=scratch;value=0;}
    unsigned scalar=sizeof(wchar_t)==2?static_cast<unsigned short>(value):static_cast<unsigned>(value);
    return encode(scalar,out,state);
}
extern "C" usize mbsrtowcs(wchar_t* out,const char** source,usize capacity,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    if(!state)state=&internal;
    if(!source || !*source) {*cx_errno_location()=CX_EINVAL;return invalid;}
    mbstate_t copy=*state;if(!out)state=&copy;
    const char* p=*source;usize written=0;
    while(!out || written<capacity) {
        mbstate_t next=*state;unsigned scalar=0;
        auto used=decode(scalar,p,string_bytes(p),&next);
        if(used==invalid || used==incomplete || (sizeof(wchar_t)==2&&scalar>0xffff)) {
            if(out)*source=p;return fail(state);
        }
        *state=next;
        if(!scalar) {if(out){out[written]=0;*source=nullptr;}return written;}
        if(out)out[written]=static_cast<wchar_t>(scalar);
        ++written;p+=used;
    }
    if(out)*source=p;
    return written;
}
extern "C" usize wcsrtombs(char* out,const wchar_t** source,usize capacity,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    if(!state)state=&internal;
    if(!source || !*source) {*cx_errno_location()=CX_EINVAL;return invalid;}
    mbstate_t copy=*state;if(!out)state=&copy;
    const wchar_t* p=*source;usize written=0;
    while(!out || written<capacity) {
        mbstate_t next=*state;char bytes[4];
        unsigned scalar=sizeof(wchar_t)==2?static_cast<unsigned short>(*p):static_cast<unsigned>(*p);
        auto count=encode(scalar,bytes,&next);
        if(count==invalid) {if(out)*source=p;return fail(state);}
        if(out && count>capacity-written)break;
        if(out)for(usize i=0;i<count;++i)out[written+i]=bytes[i];
        *state=next;
        if(!scalar) {if(out)*source=nullptr;return written;}
        written+=count;++p;
    }
    if(out)*source=p;
    return written;
}
extern "C" wint_t btowc(int byte) noexcept {
    return byte>=0 && byte<128?static_cast<wint_t>(byte):WEOF;
}
extern "C" int wctob(wint_t value) noexcept {
    return value<128?static_cast<int>(value):EOF;
}
extern "C" usize mbrtoc32(char32_t* out,const char* source,usize size,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    if(!state)state=&internal;
    if(!source) {source="";size=1;out=nullptr;}
    unsigned scalar=0;auto used=decode(scalar,source,size,state);
    if(used==invalid || used==incomplete)return used;
    if(out)*out=static_cast<char32_t>(scalar);
    return scalar?used:0;
}
extern "C" usize c32rtomb(char* out,char32_t value,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    if(!state)state=&internal;
    char scratch[4];if(!out){out=scratch;value=0;}
    return encode(static_cast<unsigned>(value),out,state);
}
