// SPDX-License-Identifier: Apache-2.0
// Real Linux x86-64 scoped POSIX temporary directory creation.
#include "include/cx/freestanding_cstdlib.hpp"
#include "include/cx/errno.hpp"
#if !defined(__linux__) || !defined(__x86_64__)
#error "Native mkdtemp currently requires Linux x86-64"
#endif
#include "kernel.hpp"

namespace {
constexpr unsigned suffix_size=6,max_path=4096,max_attempts=128,max_interrupts=8;
constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

int fill_suffix(unsigned char* bytes) noexcept {
    unsigned done=0;
    for(unsigned attempt=0;attempt<max_interrupts && done<suffix_size;++attempt) {
        // Real kernel cryptographic randomness, nonblocking before pool
        // initialization. No weak fallback seed or path-based discovery.
        const long result=kernel(318,reinterpret_cast<long>(bytes+done),suffix_size-done,1);
        if(result==-4)continue;
        if(result<=0 || result>long(suffix_size-done))return result<0?int(result):-5;
        done+=unsigned(result);
    }
    return done==suffix_size?0:-4;
}

void restore_suffix(char* suffix) noexcept {
    for(unsigned i=0;i<suffix_size;++i)suffix[i]='X';
}
}

extern "C" char* mkdtemp(char* path) noexcept {
    if(!path) {*cx_errno_location()=CX_EINVAL;return nullptr;}
    unsigned size=0;
    while(size<max_path && path[size])++size;
    if(size==max_path) {*cx_errno_location()=CX_ENAMETOOLONG;return nullptr;}
    if(size<suffix_size) {*cx_errno_location()=CX_EINVAL;return nullptr;}
    char* suffix=path+size-suffix_size;
    for(unsigned i=0;i<suffix_size;++i)
        if(suffix[i]!='X') {*cx_errno_location()=CX_EINVAL;return nullptr;}
    for(unsigned attempt=0;attempt<max_attempts;++attempt) {
        unsigned char random[suffix_size];
        const int entropy=fill_suffix(random);
        if(entropy<0) {*cx_errno_location()=cx_errno_from_os(-entropy);return nullptr;}
        // 64 URL-safe portable filename bytes, uniform 6-bit selection.
        for(unsigned i=0;i<suffix_size;++i)suffix[i]=alphabet[random[i]&63];
        long result=-4;
        for(unsigned retry=0;retry<max_interrupts && result==-4;++retry)
            result=kernel(258,-100,reinterpret_cast<long>(path),0700); // mkdirat, AT_FDCWD
        if(result==0)return path;
        restore_suffix(suffix);
        if(result!=-17) {*cx_errno_location()=cx_errno_from_os(-result);return nullptr;}
        // Existing file, directory or symlink never becomes owned by us.
        // Retry random name only on actual exclusive-create collision.
    }
    *cx_errno_location()=CX_EEXIST;return nullptr;
}
