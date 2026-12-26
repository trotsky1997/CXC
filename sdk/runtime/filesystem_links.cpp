// SPDX-License-Identifier: Apache-2.0
#if defined(CX_NATIVE_SELECTED_FS_PATHS)
#if !defined(__linux__) || !defined(__x86_64__) || __STDC_HOSTED__
#error "selected counted filesystem paths require Linux x64 freestanding"
#endif
#include "include/cx/filesystem_path_native.hpp"
#else
#define CX_FS_LINKS_NATIVE_ONLY 1
#include "include/cx/filesystem_links.hpp"
#endif
#include "filesystem_path_validation.hpp"
#include "include/cx/errno.hpp"
using usize=__SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize,usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
#ifdef _WIN64
extern "C" {
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t*,unsigned long,unsigned long,void*,unsigned long,unsigned long,void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) unsigned long __stdcall GetLastError();
__declspec(dllimport) unsigned long __stdcall GetFinalPathNameByHandleW(void*,wchar_t*,unsigned long,unsigned long);
__declspec(dllimport) int __stdcall DeviceIoControl(void*,unsigned long,void*,unsigned long,void*,unsigned long,unsigned long*,void*);
__declspec(dllimport) unsigned char __stdcall CreateSymbolicLinkW(const wchar_t*,const wchar_t*,unsigned long);
__declspec(dllimport) int __stdcall CreateHardLinkW(const wchar_t*,const wchar_t*,void*);
}
#else
#include "kernel.hpp"
#endif
namespace {
using cx::native::filesystem_detail::validate_counted_path;
#ifdef _WIN64
int win_error(unsigned long n) noexcept {
    switch(n) {
    case 2:case 3:return CX_ENOENT;case 5:case 32:case 33:case 1314:return CX_EACCES;
    case 8:case 14:return CX_ENOMEM;case 87:case 4390:return CX_EINVAL;
    case 17:return CX_EXDEV;case 80:case 183:return CX_EEXIST;
    case 206:return CX_ENAMETOOLONG;case 267:return CX_ENOTDIR;
    case 50:case 120:return CX_ENOSYS;default:return CX_EIO;
    }
}
struct owner {void* value;~owner(){if(value!=reinterpret_cast<void*>(~usize(0)))CloseHandle(value);}};
int open_path(const wchar_t* p,bool follow,owner& handle) noexcept {
    handle.value=CreateFileW(p,0,7,nullptr,3,0x02000000UL|(follow?0:0x00200000UL),nullptr);
    return handle.value==reinterpret_cast<void*>(~usize(0))?win_error(GetLastError()):0;
}
#else
int link_text(const char* p,char** out,usize* length) noexcept {
    for(usize capacity=256;capacity<=1048576;capacity*=2) {
        auto* text=static_cast<char*>(cxcrt_allocate(capacity+1,1));
        if(!text)return CX_ENOMEM;
        long n;
        do {n=kernel(267,-100,reinterpret_cast<long>(p),reinterpret_cast<long>(text),capacity);}while(n==-CX_EINTR);
        if(n<0) {cxcrt_deallocate(text);return cx_errno_from_os(-n);}
        if(static_cast<usize>(n)<capacity) {text[n]=0;*out=text;*length=n;return 0;}
        cxcrt_deallocate(text);
    }
    return CX_ENAMETOOLONG;
}
#endif
}
extern "C" int cx_fs_canonical(const cx_fs_char* p,usize size,cx_fs_char** out,usize* length) noexcept {
    if(!out||!length)return CX_EINVAL;*out=nullptr;*length=0;
    if(auto error=validate_counted_path(p,size))return error;
    if(!size)return CX_ENOENT;
#ifdef _WIN64
    owner handle{reinterpret_cast<void*>(~usize(0))};
    if(auto error=open_path(p,true,handle))return error;
    auto needed=GetFinalPathNameByHandleW(handle.value,nullptr,0,0);
    if(!needed)return win_error(GetLastError());
    if(needed>32767)return CX_ENAMETOOLONG;
    auto* text=static_cast<wchar_t*>(cxcrt_allocate((usize(needed)+1)*sizeof(wchar_t),alignof(wchar_t)));
    if(!text)return CX_ENOMEM;
    auto count=GetFinalPathNameByHandleW(handle.value,text,needed+1,0);
    if(!count||count>needed) {auto error=count?CX_ENAMETOOLONG:win_error(GetLastError());cxcrt_deallocate(text);return error;}
    // Convert the normalized DOS extended prefix to the ordinary path spelling.
    if(count>=8&&text[0]==L'\\'&&text[1]==L'\\'&&text[2]==L'?'&&text[3]==L'\\'&&
       text[4]==L'U'&&text[5]==L'N'&&text[6]==L'C'&&text[7]==L'\\') {
        text[0]=L'\\';text[1]=L'\\';for(usize i=8;i<=count;++i)text[i-6]=text[i];count-=6;
    } else if(count>=6&&text[0]==L'\\'&&text[1]==L'\\'&&text[2]==L'?'&&text[3]==L'\\'&&text[5]==L':') {
        for(usize i=4;i<=count;++i)text[i-4]=text[i];count-=4;
    }
    *out=text;*length=count;return 0;
#else
    long fd;
    do {fd=kernel(257,-100,reinterpret_cast<long>(p),0x200000|0x80000,0);}while(fd==-CX_EINTR);
    if(fd<0)return cx_errno_from_os(-fd);
    char name[64]="/proc/self/fd/",digits[24];usize count=0,pos=14;unsigned long value=fd;
    do {digits[count++]=char('0'+value%10);value/=10;}while(value);
    while(count)name[pos++]=digits[--count];name[pos]=0;
    auto result=link_text(name,out,length);(void)kernel(3,fd);
    if(!result) {
        if(!*length||(*out)[0]!='/'){cxcrt_deallocate(*out);*out=nullptr;*length=0;return CX_EIO;}
        cx_fs_info info{};auto error=cx_fs_status(*out,*length,true,&info);
        if(error) {cxcrt_deallocate(*out);*out=nullptr;*length=0;return error;}
    }
    return result;
#endif
}
#if !defined(CX_NATIVE_SELECTED_FS_PATHS)
extern "C" int cx_fs_read_symlink(const cx_fs_char* p,usize size,cx_fs_char** out,usize* length) noexcept {
    if(!out||!length)return CX_EINVAL;*out=nullptr;*length=0;
    if(auto error=validate_counted_path(p,size))return error;
#ifdef _WIN64
    owner handle{reinterpret_cast<void*>(~usize(0))};
    if(auto error=open_path(p,false,handle))return error;
    alignas(8) unsigned char buffer[16384];unsigned long bytes=0;
    if(!DeviceIoControl(handle.value,0x900a8,nullptr,0,buffer,sizeof(buffer),&bytes,nullptr))return win_error(GetLastError());
    auto u16=[&](usize i){return unsigned(buffer[i])|(unsigned(buffer[i+1])<<8);};
    auto u32=[&](usize i){return u16(i)|(u16(i+2)<<16);};
    if(bytes<16)return CX_EIO;
    const auto tag=u32(0);const usize base=tag==0xa000000cUL?20:tag==0xa0000003UL?16:0;
    if(!base||bytes<base)return CX_EINVAL;
    auto offset=u16(12),count=u16(14); // Prefer the printable target.
    if(!count){offset=u16(8);count=u16(10);}
    if((offset|count)&1 || base+offset>bytes || count>bytes-base-offset)return CX_EIO;
    auto* text=static_cast<wchar_t*>(cxcrt_allocate((count/2+1)*sizeof(wchar_t),alignof(wchar_t)));
    if(!text)return CX_ENOMEM;
    for(usize i=0;i<count/2;++i)text[i]=static_cast<wchar_t>(u16(base+offset+2*i));
    usize units=count/2;text[units]=0;
    if(units>=6&&text[0]==L'\\'&&text[1]==L'?'&&text[2]==L'?'&&text[3]==L'\\'&&text[5]==L':') {
        for(usize i=4;i<=units;++i)text[i-4]=text[i];units-=4;
    }
    *out=text;*length=units;return 0;
#else
    return link_text(p,out,length);
#endif
}
extern "C" int cx_fs_create_link(const cx_fs_char* target,usize target_size,const cx_fs_char* link,usize link_size,unsigned kind) noexcept {
    if(kind>2)return CX_EINVAL;
    if(auto error=validate_counted_path(target,target_size))return error;
    if(auto error=validate_counted_path(link,link_size))return error;
#ifdef _WIN64
    if(kind==2)return CreateHardLinkW(link,target,nullptr)?0:win_error(GetLastError());
    if(CreateSymbolicLinkW(link,target,kind|2))return 0;
    auto error=GetLastError();
    if(error==87 && CreateSymbolicLinkW(link,target,kind))return 0;
    return win_error(error==87?GetLastError():error);
#else
    long result;
    do {
        result=kind==2?kernel(265,-100,reinterpret_cast<long>(target),-100,reinterpret_cast<long>(link),0):
            kernel(266,reinterpret_cast<long>(target),-100,reinterpret_cast<long>(link));
    }while(result==-CX_EINTR);
    return result<0?cx_errno_from_os(-result):0;
#endif
}
#endif
