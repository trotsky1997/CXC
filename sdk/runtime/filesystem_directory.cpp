// SPDX-License-Identifier: Apache-2.0
#include "include/cx/filesystem_native.hpp"
#include "include/cx/errno.hpp"
using usize=__SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize,usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
#if defined(_WIN64)
extern "C" {
__declspec(dllimport) void* __stdcall FindFirstFileW(const wchar_t*,void*);
__declspec(dllimport) int __stdcall FindNextFileW(void*,void*);
__declspec(dllimport) int __stdcall FindClose(void*);
__declspec(dllimport) unsigned long __stdcall GetLastError();
}
struct cx_find_time {unsigned long low,high;};
struct cx_find_data {
    unsigned long attributes;
    cx_find_time created,accessed,modified;
    unsigned long size_high,size_low,reserved0,reserved1;
    wchar_t name[260],alternate[14];
};
struct cx_fs_directory {void* handle;cx_find_data data;bool first,finished;};
namespace {
void* const invalid_handle=reinterpret_cast<void*>(~usize(0));
int windows_error(unsigned long value) noexcept {
    switch(value){
    case 2:case 3:return CX_ENOENT;case 5:case 32:return CX_EACCES;case 6:return CX_EBADF;
    case 8:case 14:return CX_ENOMEM;case 87:case 123:return CX_EINVAL;case 206:return CX_ENAMETOOLONG;
    case 267:return CX_ENOTDIR;default:return CX_EIO;
    }
}
}
#elif defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
struct cx_fs_directory {long handle;usize position,available;alignas(8) unsigned char data[4096];};
#else
#error "native directory iteration currently supports Linux64 and Windows64"
#endif

extern "C" void cx_fs_directory_close(cx_fs_directory* directory) noexcept {
    if(!directory)return;
#if defined(_WIN64)
    if(directory->handle!=invalid_handle)FindClose(directory->handle);
#else
    if(directory->handle>=0)kernel(3,directory->handle);
#endif
    cxcrt_deallocate(directory);
}
extern "C" int cx_fs_directory_open(const cx_fs_char* text,usize length,cx_fs_directory** out) noexcept {
    if(!out)return CX_EINVAL;*out=nullptr;
    cx_fs_info info{};if(auto error=cx_fs_status(text,length,true,&info))return error;
    if(info.type!=CX_FS_DIRECTORY)return CX_ENOTDIR;
    auto* directory=static_cast<cx_fs_directory*>(cxcrt_allocate(sizeof(cx_fs_directory),alignof(cx_fs_directory)));
    if(!directory)return CX_ENOMEM;
#if defined(_WIN64)
    directory->handle=invalid_handle;directory->first=true;directory->finished=false;
    wchar_t* absolute=nullptr;usize absolute_size=0;
    if(auto error=cx_fs_absolute(text,length,&absolute,&absolute_size)){cxcrt_deallocate(directory);return error;}
    const bool extended=absolute_size>=4&&absolute[0]==L'\\'&&absolute[1]==L'\\'&&(absolute[2]==L'?'||absolute[2]==L'.')&&absolute[3]==L'\\';
    const bool unc=!extended&&absolute_size>=2&&absolute[0]==L'\\'&&absolute[1]==L'\\';
    const usize prefix=!extended&&absolute_size>=248?(unc?8:4):0,skip=prefix&&unc?2:0;
    const bool separator=absolute_size&&(absolute[absolute_size-1]==L'\\'||absolute[absolute_size-1]==L'/');
    const auto search_size=prefix+absolute_size-skip+(separator?0:1)+1;
    if(search_size>=32767){cx_fs_free(absolute);cxcrt_deallocate(directory);return CX_ENAMETOOLONG;}
    auto* search=static_cast<wchar_t*>(cxcrt_allocate((search_size+1)*sizeof(wchar_t),alignof(wchar_t)));
    if(!search){cx_fs_free(absolute);cxcrt_deallocate(directory);return CX_ENOMEM;}
    usize position=0;
    if(prefix){const wchar_t* marker=unc?L"\\\\?\\UNC\\":L"\\\\?\\";for(;position<prefix;++position)search[position]=marker[position];}
    for(usize i=skip;i<absolute_size;++i)search[position++]=absolute[i]==L'/'?L'\\':absolute[i];
    if(!separator)search[position++]=L'\\';search[position++]=L'*';search[position]=0;
    directory->handle=FindFirstFileW(search,&directory->data);
    auto error=directory->handle==invalid_handle?GetLastError():0;
    cxcrt_deallocate(search);cx_fs_free(absolute);
    if(error&&error!=2&&error!=18){cxcrt_deallocate(directory);return windows_error(error);}
    if(directory->handle==invalid_handle)directory->finished=true;
#else
    long handle;do{handle=kernel(257,-100,reinterpret_cast<long>(text),0x10000|0x80000,0);}while(handle==-CX_EINTR);
    if(handle<0){cxcrt_deallocate(directory);return cx_errno_from_os(-handle);}
    directory->handle=handle;directory->position=directory->available=0;
#endif
    *out=directory;return 0;
}
extern "C" int cx_fs_directory_next(cx_fs_directory* directory,cx_fs_char** out,usize* length,int* type) noexcept {
    if(!out||!length||!type)return CX_EINVAL;*out=nullptr;*length=0;*type=CX_FS_NONE;
    if(!directory)return CX_EINVAL;
    for(;;){
#if defined(_WIN64)
        if(directory->finished)return 0;
        if(directory->first)directory->first=false;
        else if(!FindNextFileW(directory->handle,&directory->data)){
            auto error=GetLastError();directory->finished=true;return error==18?0:windows_error(error);
        }
        const auto* name=directory->data.name;usize size=0;while(size<260&&name[size])++size;
        if(size==260)return CX_ENAMETOOLONG;
        int entry_type=(directory->data.attributes&0x10)?CX_FS_DIRECTORY:CX_FS_REGULAR;
        if(directory->data.attributes&0x400)entry_type=(directory->data.reserved0==0xa000000cUL||directory->data.reserved0==0xa0000003UL)?CX_FS_SYMLINK:CX_FS_UNKNOWN;
#else
        if(directory->position==directory->available){
            long count;do{count=kernel(217,directory->handle,reinterpret_cast<long>(directory->data),sizeof(directory->data));}while(count==-CX_EINTR);
            if(count<0)return cx_errno_from_os(-count);if(!count)return 0;
            if(static_cast<usize>(count)>sizeof(directory->data))return CX_EIO;
            directory->position=0;directory->available=static_cast<usize>(count);
        }
        const auto position=directory->position;
        // Linux x86-64 getdents64 records have a 19-byte prefix, a
        // nonempty terminated name and padding to the next 8-byte boundary.
        if(position>directory->available||directory->available-position<24)return CX_EIO;
        const auto* record=directory->data+position;
        const usize record_size=usize(record[16])|(usize(record[17])<<8);
        if(record_size<24||record_size%8||record_size>directory->available-position)return CX_EIO;
        const auto* name=reinterpret_cast<const char*>(record+19);
        usize size=0;while(size<record_size-19&&name[size]){
            if(name[size]=='/')return CX_EIO;
            ++size;
        }
        if(!size||size==record_size-19)return CX_EIO;
        directory->position+=record_size;
        int entry_type=CX_FS_UNKNOWN;
        switch(record[18]){case 1:entry_type=CX_FS_FIFO;break;case 2:entry_type=CX_FS_CHARACTER;break;
        case 4:entry_type=CX_FS_DIRECTORY;break;case 6:entry_type=CX_FS_BLOCK;break;case 8:entry_type=CX_FS_REGULAR;break;
        case 10:entry_type=CX_FS_SYMLINK;break;case 12:entry_type=CX_FS_SOCKET;break;default:break;}
#endif
        if((size==1&&name[0]==static_cast<cx_fs_char>('.'))||(size==2&&name[0]==static_cast<cx_fs_char>('.')&&name[1]==static_cast<cx_fs_char>('.')))continue;
        auto* copied=static_cast<cx_fs_char*>(cxcrt_allocate((size+1)*sizeof(cx_fs_char),alignof(cx_fs_char)));
        if(!copied)return CX_ENOMEM;
        for(usize i=0;i<=size;++i)copied[i]=name[i];
        *out=copied;*length=size;*type=entry_type;return 0;
    }
}
