// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native freestanding cstdlib requires -ffreestanding"
#endif
// Actual selected resource/integer/binary32+64 and guarded x87 conversion/POSIX
// temporary directory surface. No hosted include_next, termination/startup,
// locale switching, or other long double ABI claims. Environment mutation
// is available only with explicit Linux system ABI linkage.
// The existing implementation's private cstdlib.hpp also declares a
// nonselected cxcrt C++ helper. Publish only actual selected exports.
#include "float_parse.hpp"
namespace std {using ::strtof,::strtod,::atof;}
#if defined(__linux__) && defined(__x86_64__) && __LDBL_MANT_DIG__ == 64 && __LDBL_MAX_EXP__ == 16384
namespace std {using ::strtold;}
#endif
extern "C" long strtol(const char*, char**, int) noexcept;
extern "C" unsigned long strtoul(const char*, char**, int) noexcept;
extern "C" long long strtoll(const char*, char**, int) noexcept;
extern "C" unsigned long long strtoull(const char*, char**, int) noexcept;
extern "C" int atoi(const char*) noexcept;
extern "C" long atol(const char*) noexcept;
extern "C" long long atoll(const char*) noexcept;
namespace std {using ::strtol,::strtoul,::strtoll,::strtoull,::atoi,::atol,::atoll;}
#include "native_allocation_api.hpp"
extern "C" void* calloc(__SIZE_TYPE__, __SIZE_TYPE__) noexcept;
extern "C" void* aligned_alloc(__SIZE_TYPE__, __SIZE_TYPE__) noexcept;
extern "C" void* realloc(void*, __SIZE_TYPE__) noexcept;
namespace std {using ::calloc,::aligned_alloc,::realloc;}
#if defined(__linux__) && defined(__x86_64__)
// The Linux entry code publishes envp only when the link requests it.
// Reads borrow the original NUL-terminated values, including an empty
// value. Only an exact key before '=' can match. No copy or allocation.
extern "C" char** environ;
#if defined(__CX_NATIVE_SYSTEM_ABI__)
#include <cx/native_linux_system.hpp>
#include <dlfcn.h>
// Normal process exit is provided by the explicitly selected Linux C ABI.
extern "C" [[noreturn]] void exit(int) noexcept;
namespace std { using ::exit; }
extern "C" char* getenv(const char*) noexcept;
extern "C" int cx_system_setenv(const char*,const char*,int) noexcept asm("setenv");
extern "C" int cx_system_unsetenv(const char*) noexcept asm("unsetenv");

namespace cx::native::linux_system {
// The selected startup slot holds the original envp. glibc may allocate a
// new pointer table on mutation. Obtain the live table location before
// changing anything, and publish it only after a successful mutation.
// Preserve the ordinary C declaration of environ used by child launchers.
inline int update_environment(const char* key,const char* value,int replace,bool remove) noexcept {
    char*** table=static_cast<char***>(::dlsym(nullptr,"__environ"));
    if(!table){errno=ENOSYS;return -1;}
    const int rc=remove?cx_system_unsetenv(key):cx_system_setenv(key,value,replace);
    if(rc!=0)return failed();
    ::environ=*table;
    return 0;
}
}
inline int setenv(const char* key,const char* value,int replace) noexcept {
    return cx::native::linux_system::update_environment(key,value,replace,false);
}
inline int unsetenv(const char* key) noexcept {
    return cx::native::linux_system::update_environment(key,nullptr,0,true);
}
#else
extern "C" inline char* getenv(const char* key) noexcept {
    if(!key||!*key||!environ)return nullptr;
    __SIZE_TYPE__ length=0;
    while(key[length]){
        if(key[length]=='=')return nullptr;
        ++length;
    }
    for(char** item=environ;*item;++item) {
        char* entry=*item;
        __SIZE_TYPE__ i=0;
        while(i<length&&entry[i]==key[i])++i;
        if(i==length&&entry[i]=='=')return entry+i+1;
    }
    return nullptr;
}
#endif
namespace std {using ::getenv;}
// Explicit writable NUL-terminated caller template ending in six X.
// Actual exclusive directory creation; returned pointer is that template.
// Failure preserves the original template and creates no usable directory.
extern "C" char* mkdtemp(char*) noexcept;
#endif
