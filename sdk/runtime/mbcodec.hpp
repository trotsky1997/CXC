// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "include/cx/mbstate.hpp"
#include "include/cx/utf8.hpp"
#include "include/cx/utf32.hpp"
#include "include/cx/errno.hpp"
namespace cx::detail::mb {
using usize=__SIZE_TYPE__;
constexpr usize invalid=usize(-1),incomplete=usize(-2);
static inline void clear(mbstate_t* state) noexcept {*state={};}
static inline bool initial(const mbstate_t& state) noexcept {
    if(state.count || state.expected || state.surrogate)return false;
    for(auto byte:state.pending)if(byte)return false;
    return true;
}
static inline usize fail(mbstate_t* state) noexcept {
    clear(state);*cx_errno_location()=CX_EILSEQ;return invalid;
}
static inline unsigned sequence(unsigned byte) noexcept {
    return byte<0x80?1:byte>=0xc2&&byte<=0xdf?2:byte>=0xe0&&byte<=0xef?3:byte>=0xf0&&byte<=0xf4?4:0;
}
static inline bool continuation(unsigned first,unsigned index,unsigned byte) noexcept {
    if(byte<0x80 || byte>0xbf)return false;
    return index!=1 || !((first==0xe0&&byte<0xa0)||(first==0xed&&byte>0x9f)||
        (first==0xf0&&byte<0x90)||(first==0xf4&&byte>0x8f));
}
// Returns bytes consumed from this call, including one for the NUL scalar.
static inline usize decode(unsigned& scalar,const char* source,usize size,mbstate_t* state) noexcept {
    if(state->surrogate || state->count>3 || (state->count && state->expected!=sequence(state->pending[0])) ||
        (!state->count&&state->expected))return fail(state);
    if(state->count && state->count>=state->expected)return fail(state);
    usize used=0;
    while(used<size) {
        const unsigned byte=static_cast<unsigned char>(source[used]);
        if(!state->count) {
            state->expected=static_cast<unsigned char>(sequence(byte));
            if(!state->expected)return fail(state);
        } else if(!continuation(state->pending[0],state->count,byte))return fail(state);
        state->pending[state->count++]=static_cast<unsigned char>(byte);++used;
        if(state->count==state->expected) {
            auto result=cx_utf8_decode_one(reinterpret_cast<const char*>(state->pending),state->count,&scalar);
            if(result.status!=CX_UTF_OK)return fail(state);
            clear(state);return used;
        }
    }
    return incomplete;
}
static inline usize encode(unsigned scalar,char* output,mbstate_t* state) noexcept {
    if(!initial(*state) || scalar>0x10ffff || (scalar>=0xd800&&scalar<=0xdfff))return fail(state);
    auto result=cx_utf32_to_utf8(&scalar,1,output,4);
    if(result.status!=CX_UTF_OK)return fail(state);
    clear(state);return result.written;
}
static inline usize string_bytes(const char* p) noexcept {
    auto expected=sequence(static_cast<unsigned char>(*p));usize n=1;
    while(n<expected && p[n-1]) {if(!p[n])return n+1;++n;}
    return n;
}
}
