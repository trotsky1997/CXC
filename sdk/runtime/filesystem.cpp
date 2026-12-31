// SPDX-License-Identifier: Apache-2.0
// Normal filesystem operations using the OS ABI, without a host CRT or FILE.
#if defined(CX_NATIVE_SELECTED_FS_PATHS)
#if !defined(__linux__) || !defined(__x86_64__) || __STDC_HOSTED__
#error "selected counted filesystem paths require Linux x64 freestanding"
#endif
#include "include/cx/filesystem_path_native.hpp"
#else
#include "include/cx/filesystem_native.hpp"
#endif
#include "filesystem_path_validation.hpp"
#include "include/cx/errno.hpp"
using usize=__SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize,usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
#if !defined(CX_NATIVE_SELECTED_FS_PATHS)
extern "C" char* getenv(const char*);
#endif

#if defined(_WIN64)
extern "C" {
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t*,unsigned long,unsigned long,void*,unsigned long,unsigned long,void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) unsigned long __stdcall GetLastError();
__declspec(dllimport) unsigned long __stdcall GetFullPathNameW(const wchar_t*,unsigned long,wchar_t*,wchar_t**);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesW(const wchar_t*);
__declspec(dllimport) int __stdcall GetFileInformationByHandle(void*,void*);
__declspec(dllimport) int __stdcall GetFileInformationByHandleEx(void*,int,void*,unsigned long);
__declspec(dllimport) int __stdcall CreateDirectoryW(const wchar_t*,void*);
__declspec(dllimport) int __stdcall RemoveDirectoryW(const wchar_t*);
__declspec(dllimport) int __stdcall DeleteFileW(const wchar_t*);
__declspec(dllimport) int __stdcall MoveFileExW(const wchar_t*,const wchar_t*,unsigned long);
__declspec(dllimport) int __stdcall SetFilePointerEx(void*,long long,long long*,unsigned long);
__declspec(dllimport) int __stdcall SetEndOfFile(void*);
__declspec(dllimport) int __stdcall ReadFile(void*,void*,unsigned long,unsigned long*,void*);
__declspec(dllimport) int __stdcall WriteFile(void*,const void*,unsigned long,unsigned long*,void*);
__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryW(unsigned long,wchar_t*);
__declspec(dllimport) unsigned long __stdcall GetTempPathW(unsigned long,wchar_t*);
__declspec(dllimport) int __stdcall SetCurrentDirectoryW(const wchar_t*);
}
#elif defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
#else
#error "native filesystem currently supports Linux64 and Windows64"
#endif

namespace {
using cx::native::filesystem_detail::validate_counted_path;
bool same_file(const cx_fs_info& a,const cx_fs_info& b) noexcept {
    return a.device==b.device && a.inode==b.inode;
}
bool newer(const cx_fs_info& a,const cx_fs_info& b) noexcept {
    return a.modified_seconds>b.modified_seconds ||
        (a.modified_seconds==b.modified_seconds&&a.modified_nanoseconds>b.modified_nanoseconds);
}
#if defined(_WIN64)
void* const invalid_handle=reinterpret_cast<void*>(~usize(0));
int os_error(unsigned long value) noexcept {
    switch(value){
    case 2:case 3:return CX_ENOENT;
    case 4:return CX_EMFILE;
    case 5:case 32:case 33:return CX_EACCES;
    case 6:return CX_EBADF;
    case 8:case 14:return CX_ENOMEM;
    case 17:return CX_EXDEV;
    case 19:return CX_EROFS;
    case 38:case 109:return CX_EPIPE;
    case 50:case 120:return CX_ENOSYS;
    case 80:case 183:return CX_EEXIST;
    case 87:case 123:return CX_EINVAL;
    case 112:return CX_ENOSPC;
    case 145:return CX_ENOTEMPTY;
    case 206:return CX_ENAMETOOLONG;
    case 267:return CX_ENOTDIR;
    case 1113:return CX_EILSEQ;
    case 1921:return CX_ELOOP;
    default:return CX_EIO;
    }
}
struct native_path {
    const wchar_t* value=nullptr;
    wchar_t* owned=nullptr;
    int error=0;
    native_path(const wchar_t* text,usize size) noexcept {
        error=validate_counted_path(text,size);if(error)return;
        if(size>32766){error=CX_ENAMETOOLONG;return;}
        value=text;
        if(size<248 || (size>=4&&text[0]==L'\\'&&text[1]==L'\\'&&(text[2]==L'?'||text[2]==L'.')&&text[3]==L'\\'))return;
        auto needed=GetFullPathNameW(text,0,nullptr,nullptr);
        if(!needed){error=os_error(GetLastError());return;}
        if(needed>32759){error=CX_ENAMETOOLONG;return;}
        auto* full=static_cast<wchar_t*>(cxcrt_allocate(usize(needed)*sizeof(wchar_t),alignof(wchar_t)));
        if(!full){error=CX_ENOMEM;return;}
        const auto length=GetFullPathNameW(text,needed,full,nullptr);
        if(!length||length>=needed){error=length?CX_ENAMETOOLONG:os_error(GetLastError());cxcrt_deallocate(full);return;}
        const bool unc=length>=2&&full[0]==L'\\'&&full[1]==L'\\';
        const usize prefix=unc?8:4,skip=unc?2:0;
        owned=static_cast<wchar_t*>(cxcrt_allocate((prefix+length-skip+1)*sizeof(wchar_t),alignof(wchar_t)));
        if(!owned){error=CX_ENOMEM;cxcrt_deallocate(full);return;}
        const wchar_t* marker=unc?L"\\\\?\\UNC\\":L"\\\\?\\";
        for(usize i=0;i<prefix;++i)owned[i]=marker[i];
        for(usize i=skip;i<=length;++i)owned[prefix+i-skip]=full[i]==L'/'?L'\\':full[i];
        cxcrt_deallocate(full);value=owned;
    }
    ~native_path(){cxcrt_deallocate(owned);}
};
struct handle {
    void* value=invalid_handle;
    explicit handle(void* h) noexcept:value(h){}
    ~handle(){if(value!=invalid_handle)CloseHandle(value);}
    int close() noexcept {if(value==invalid_handle)return 0;auto* h=value;value=invalid_handle;return CloseHandle(h)?0:os_error(GetLastError());}
};
struct file_time {unsigned long low,high;};
struct handle_info {
    unsigned long attributes;
    file_time created,accessed,modified;
    unsigned long volume,size_high,size_low,links,index_high,index_low;
};
int information(void* handle,bool follow,cx_fs_info& out) noexcept {
    handle_info info{};
    if(!GetFileInformationByHandle(handle,&info))return os_error(GetLastError());
    out={};out.type=(info.attributes&0x10)?CX_FS_DIRECTORY:CX_FS_REGULAR;
    if(!follow&&(info.attributes&0x400)){
        struct tag_info {unsigned long attributes,tag;} tag{};
        if(!GetFileInformationByHandleEx(handle,9,&tag,sizeof(tag)))return os_error(GetLastError());
        out.type=(tag.tag==0xa000000cUL||tag.tag==0xa0000003UL)?CX_FS_SYMLINK:CX_FS_UNKNOWN;
    }
    out.permissions=0444|((info.attributes&1)?0:0222)|((info.attributes&0x10)?0111:0);
    out.size=(static_cast<unsigned long long>(info.size_high)<<32)|info.size_low;
    out.links=info.links;out.device=info.volume;
    out.inode=(static_cast<unsigned long long>(info.index_high)<<32)|info.index_low;
    const auto ticks=(static_cast<unsigned long long>(info.modified.high)<<32)|info.modified.low;
    constexpr unsigned long long epoch=116444736000000000ULL,second=10000000;
    if(ticks>=epoch){const auto delta=ticks-epoch;out.modified_seconds=static_cast<long long>(delta/second);out.modified_nanoseconds=unsigned(delta%second)*100;}
    else {const auto delta=epoch-ticks;out.modified_seconds=-static_cast<long long>(delta/second);auto part=delta%second;if(part){--out.modified_seconds;out.modified_nanoseconds=unsigned(second-part)*100;}}
    return 0;
}
#else
// Linux x86-64 struct stat from the syscall ABI, independent of libc headers.
struct kernel_stat {
    unsigned long device,inode,links;
    unsigned mode,uid,gid,padding;
    unsigned long special_device;
    long size,block_size,blocks;
    unsigned long accessed_seconds,accessed_nanoseconds,modified_seconds,modified_nanoseconds,changed_seconds,changed_nanoseconds;
    long reserved[3];
};
static_assert(sizeof(kernel_stat)==144 && alignof(kernel_stat)==8);
static_assert(__builtin_offsetof(kernel_stat,mode)==24 && __builtin_offsetof(kernel_stat,size)==48 &&
              __builtin_offsetof(kernel_stat,modified_seconds)==88 && __builtin_offsetof(kernel_stat,modified_nanoseconds)==96);
int os_error(long result) noexcept {return result<0?cx_errno_from_os(-result):0;}
void information(const kernel_stat& source,cx_fs_info& out) noexcept {
    out={};
    switch(source.mode&0170000){
    case 0100000:out.type=CX_FS_REGULAR;break;case 0040000:out.type=CX_FS_DIRECTORY;break;
    case 0120000:out.type=CX_FS_SYMLINK;break;case 0060000:out.type=CX_FS_BLOCK;break;
    case 0020000:out.type=CX_FS_CHARACTER;break;case 0010000:out.type=CX_FS_FIFO;break;
    case 0140000:out.type=CX_FS_SOCKET;break;default:out.type=CX_FS_UNKNOWN;break;
    }
    out.permissions=source.mode&07777;out.size=static_cast<unsigned long long>(source.size);
    out.links=source.links;out.device=source.device;out.inode=source.inode;
    out.modified_seconds=static_cast<long long>(source.modified_seconds);out.modified_nanoseconds=unsigned(source.modified_nanoseconds);
}
struct handle {
    long value=-1;
    explicit handle(long fd) noexcept:value(fd){}
    ~handle(){if(value>=0)kernel(3,value);}
    // close must not be retried after EINTR: the fd may already be released.
    int close() noexcept {if(value<0)return 0;auto fd=value;value=-1;return os_error(kernel(3,fd));}
};
long open_file(const char* path,long flags,long permissions=0) noexcept {
    // Reject FIFOs by their opened kind without waiting for a remote
    // reader or writer. O_NONBLOCK has no effect on regular disk files.
    flags |= 04000;
    long fd;do{fd=kernel(257,-100,reinterpret_cast<long>(path),flags,permissions);}while(fd==-CX_EINTR);
    return fd;
}
#endif
}

extern "C" void cx_fs_free(void* memory) noexcept {cxcrt_deallocate(memory);}
extern "C" int cx_fs_status(const cx_fs_char* text,usize size,bool follow,cx_fs_info* out) noexcept {
    if(!out)return CX_EINVAL;*out={};
#if defined(_WIN64)
    native_path path(text,size);if(path.error)return path.error;
    handle file(CreateFileW(path.value,0,7,nullptr,3,0x02000000UL|(follow?0:0x00200000UL),nullptr));
    if(file.value==invalid_handle)return os_error(GetLastError());
    return information(file.value,follow,*out);
#else
    if(auto error=validate_counted_path(text,size))return error;
    kernel_stat info{};long result;
    do{result=kernel(262,-100,reinterpret_cast<long>(text),reinterpret_cast<long>(&info),follow?0:256);}while(result==-CX_EINTR);
    if(result<0)return os_error(result);information(info,*out);return 0;
#endif
}
extern "C" int cx_fs_create_directory(const cx_fs_char* text,usize size,bool* created) noexcept {
    return cx_fs_create_directory_mode(text,size,0777,created);
}
extern "C" int cx_fs_create_directory_mode(const cx_fs_char* text,usize size,unsigned mode,bool* created) noexcept {
    if(!created)return CX_EINVAL;*created=false;
#if defined(_WIN64)
    native_path path(text,size);if(path.error)return path.error;
    if(CreateDirectoryW(path.value,nullptr)){*created=true;return 0;}
    auto error=os_error(GetLastError());
#else
    if(auto error=validate_counted_path(text,size))return error;
    auto result=kernel(258,-100,reinterpret_cast<long>(text),mode&07777);
    if(result==0){*created=true;return 0;}auto error=os_error(result);
#endif
    if(error==CX_EEXIST){cx_fs_info info{};auto status=cx_fs_status(text,size,true,&info);if(!status&&info.type==CX_FS_DIRECTORY)return 0;}
    return error;
}
extern "C" int cx_fs_remove(const cx_fs_char* text,usize size,bool* removed) noexcept {
    if(!removed)return CX_EINVAL;*removed=false;
#if defined(_WIN64)
    native_path path(text,size);if(path.error)return path.error;
    const auto attributes=GetFileAttributesW(path.value);
    if(attributes==0xffffffffUL){auto error=os_error(GetLastError());return error==CX_ENOENT?0:error;}
    const auto ok=(attributes&0x10)?RemoveDirectoryW(path.value):DeleteFileW(path.value);
    if(ok){*removed=true;return 0;}auto error=os_error(GetLastError());
#else
    if(auto error=validate_counted_path(text,size))return error;
    cx_fs_info info{};auto error=cx_fs_status(text,size,false,&info);
    if(error==CX_ENOENT)return 0;if(error)return error;
    auto result=kernel(263,-100,reinterpret_cast<long>(text),info.type==CX_FS_DIRECTORY?512:0);
    if(!result){*removed=true;return 0;}error=os_error(result);
#endif
    return error==CX_ENOENT?0:error;
}
extern "C" int cx_fs_rename(const cx_fs_char* from,usize from_size,const cx_fs_char* to,usize to_size) noexcept {
#if defined(_WIN64)
    native_path source(from,from_size),target(to,to_size);if(source.error)return source.error;if(target.error)return target.error;
    return MoveFileExW(source.value,target.value,1|8)?0:os_error(GetLastError());
#else
    if(auto error=validate_counted_path(from,from_size))return error;if(auto error=validate_counted_path(to,to_size))return error;
    return os_error(kernel(264,-100,reinterpret_cast<long>(from),-100,reinterpret_cast<long>(to)));
#endif
}
#if !defined(CX_NATIVE_SELECTED_FS_PATHS)
extern "C" int cx_fs_resize(const cx_fs_char* text,usize size,unsigned long long length) noexcept {
    if(length>0x7fffffffffffffffULL)return CX_EFBIG;
#if defined(_WIN64)
    native_path path(text,size);if(path.error)return path.error;
    handle file(CreateFileW(path.value,0x40000000UL,7,nullptr,3,0x80,nullptr));
    if(file.value==invalid_handle)return os_error(GetLastError());
    if(!SetFilePointerEx(file.value,static_cast<long long>(length),nullptr,0)||!SetEndOfFile(file.value))return os_error(GetLastError());
    return file.close();
#else
    if(auto error=validate_counted_path(text,size))return error;
    return os_error(kernel(76,reinterpret_cast<long>(text),static_cast<long>(length)));
#endif
}
#endif
extern "C" int cx_fs_copy_file(const cx_fs_char* from,usize from_size,const cx_fs_char* to,usize to_size,unsigned options,bool* copied) noexcept {
    if(!copied || (options!=0&&options!=1&&options!=2&&options!=4))return CX_EINVAL;*copied=false;
    cx_fs_info source_info{},target_info{};bool existed=false;
#if defined(_WIN64)
    native_path source_path(from,from_size),target_path(to,to_size);if(source_path.error)return source_path.error;if(target_path.error)return target_path.error;
    handle source(CreateFileW(source_path.value,0x80000000UL,7,nullptr,3,0x02000000UL,nullptr));
    if(source.value==invalid_handle)return os_error(GetLastError());
    if(auto error=information(source.value,true,source_info))return error;
#else
    if(auto error=validate_counted_path(from,from_size))return error;if(auto error=validate_counted_path(to,to_size))return error;
    handle source(open_file(from,0x80000));if(source.value<0)return os_error(source.value);
    kernel_stat native_source{};auto result=kernel(5,source.value,reinterpret_cast<long>(&native_source));if(result<0)return os_error(result);
    information(native_source,source_info);
#endif
    if(source_info.type!=CX_FS_REGULAR)return CX_EINVAL;
    auto target_status=cx_fs_status(to,to_size,true,&target_info);
    if(target_status!=CX_ENOENT&&target_status!=CX_ENOTDIR&&target_status)return target_status;
    if(!target_status){
        existed=true;
        if(same_file(source_info,target_info))return CX_EEXIST;
        if(target_info.type!=CX_FS_REGULAR)return CX_EINVAL;
        if(options==1)return 0;if(options==0)return CX_EEXIST;if(options==4&&!newer(source_info,target_info))return 0;
    }
#if defined(_WIN64)
    handle target(CreateFileW(target_path.value,0x40000000UL,7,nullptr,existed?3:1,0x80,nullptr));
    if(target.value==invalid_handle)return os_error(GetLastError());
    if(auto error=information(target.value,true,target_info))return error;
#else
    handle target(open_file(to,1|0x80000|(existed?0:(64|128)),source_info.permissions&0777));
    if(target.value<0)return os_error(target.value);
    kernel_stat native_target{};result=kernel(5,target.value,reinterpret_cast<long>(&native_target));if(result<0)return os_error(result);
    information(native_target,target_info);
#endif
    // Re-read identity on the opened destination before any truncation. An
    // existing file may have been replaced after the initial path lookup.
    if(same_file(source_info,target_info))return CX_EEXIST;
    if(target_info.type!=CX_FS_REGULAR)return CX_EINVAL;
    if(existed&&options==4&&!newer(source_info,target_info))return 0;
#if defined(_WIN64)
    if(!SetEndOfFile(target.value))return os_error(GetLastError());
#else
    result=kernel(77,target.value,0);if(result<0)return os_error(result);
#endif
    unsigned char buffer[4096];
    for(;;){
#if defined(_WIN64)
        unsigned long count=0;if(!ReadFile(source.value,buffer,sizeof(buffer),&count,nullptr))return os_error(GetLastError());
#else
        long count;do{count=kernel(0,source.value,reinterpret_cast<long>(buffer),sizeof(buffer));}while(count==-CX_EINTR);
        if(count<0)return os_error(count);
#endif
        if(!count)break;
        usize offset=0;
        while(offset<static_cast<usize>(count)){
#if defined(_WIN64)
            unsigned long done=0;if(!WriteFile(target.value,buffer+offset,static_cast<unsigned long>(count-offset),&done,nullptr))return os_error(GetLastError());
#else
            long done;do{done=kernel(1,target.value,reinterpret_cast<long>(buffer+offset),static_cast<long>(count-offset));}while(done==-CX_EINTR);
            if(done<0)return os_error(done);
#endif
            if(!done)return CX_EIO;offset+=static_cast<usize>(done);
        }
    }
#if !defined(_WIN64)
    result=kernel(91,target.value,source_info.permissions&0777);if(result<0)return os_error(result);
#endif
    if(auto error=target.close())return error;if(auto error=source.close())return error;
    *copied=true;return 0;
}
extern "C" int cx_fs_current_path(cx_fs_char** out,usize* length) noexcept {
    if(!out||!length)return CX_EINVAL;*out=nullptr;*length=0;
    usize capacity=256;
    for(;;){
        if(capacity>usize(-1)/sizeof(cx_fs_char))return CX_ENOMEM;
        auto* buffer=static_cast<cx_fs_char*>(cxcrt_allocate(capacity*sizeof(cx_fs_char),alignof(cx_fs_char)));
        if(!buffer)return CX_ENOMEM;
#if defined(_WIN64)
        auto used=GetCurrentDirectoryW(static_cast<unsigned long>(capacity),buffer);
        if(!used){const auto error=os_error(GetLastError());cxcrt_deallocate(buffer);return error;}
        if(used<capacity){*out=buffer;*length=used;return 0;}
        cxcrt_deallocate(buffer);capacity=usize(used)+1;
        if(capacity>32767)return CX_ENAMETOOLONG;
#else
        auto used=kernel(79,reinterpret_cast<long>(buffer),static_cast<long>(capacity));
        if(used>0){
            if(static_cast<usize>(used)>capacity||used<2||buffer[used-1]!=0){cxcrt_deallocate(buffer);return CX_EIO;}
            if(buffer[0]!='/'){cxcrt_deallocate(buffer);return CX_ENOENT;}
            *out=buffer;*length=static_cast<usize>(used)-1;return 0;
        }
        cxcrt_deallocate(buffer);if(used!=-CX_ERANGE)return used==0?CX_EIO:os_error(used);
#if defined(CX_NATIVE_SELECTED_FS_PATHS)
        if(capacity>cx::native::filesystem_detail::path_limit/2)return CX_ENAMETOOLONG;
#else
        if(capacity>usize(-1)/2)return CX_ENOMEM;
#endif
        capacity*=2;
#endif
    }
}
extern "C" int cx_fs_set_current_path(const cx_fs_char* text,usize size) noexcept {
#if defined(_WIN64)
    native_path path(text,size);if(path.error)return path.error;
    return SetCurrentDirectoryW(path.value)?0:os_error(GetLastError());
#else
    if(auto error=validate_counted_path(text,size))return error;return os_error(kernel(80,reinterpret_cast<long>(text)));
#endif
}
extern "C" int cx_fs_absolute(const cx_fs_char* text,usize size,cx_fs_char** out,usize* length) noexcept {
    if(!out||!length)return CX_EINVAL;*out=nullptr;*length=0;
    if(auto error=validate_counted_path(text,size))return error;
#if defined(_WIN64)
    auto required=GetFullPathNameW(text,0,nullptr,nullptr);
    if(!required)return os_error(GetLastError());
    for(;;){
        if(required>32767)return CX_ENAMETOOLONG;
        auto* buffer=static_cast<wchar_t*>(cxcrt_allocate(usize(required)*sizeof(wchar_t),alignof(wchar_t)));
        if(!buffer)return CX_ENOMEM;
        const auto used=GetFullPathNameW(text,required,buffer,nullptr);
        if(!used){const auto error=os_error(GetLastError());cxcrt_deallocate(buffer);return error;}
        if(used<required){*out=buffer;*length=used;return 0;}
        cxcrt_deallocate(buffer);required=used+1;
    }
#else
    cx_fs_char* cwd=nullptr;usize cwd_size=0;
    const bool absolute=size&&text[0]=='/';
    if(!absolute){if(auto error=cx_fs_current_path(&cwd,&cwd_size))return error;}
    const usize separator=!absolute&&cwd_size&&cwd[cwd_size-1]!='/'?1:0;
    if(size>usize(-1)-cwd_size-separator-1){cxcrt_deallocate(cwd);return CX_ENAMETOOLONG;}
#if defined(CX_NATIVE_SELECTED_FS_PATHS)
    if(cwd_size+separator+size>cx::native::filesystem_detail::path_limit){cxcrt_deallocate(cwd);return CX_ENAMETOOLONG;}
#endif
    auto* result=static_cast<char*>(cxcrt_allocate(cwd_size+separator+size+1,alignof(char)));
    if(!result){cxcrt_deallocate(cwd);return CX_ENOMEM;}
    usize position=0;for(;position<cwd_size;++position)result[position]=cwd[position];
    if(separator)result[position++]='/';for(usize i=0;i<size;++i)result[position++]=text[i];result[position]=0;
    cxcrt_deallocate(cwd);*out=result;*length=position;return 0;
#endif
}
#if !defined(CX_NATIVE_SELECTED_FS_PATHS)
extern "C" int cx_fs_temp_path(cx_fs_char** out,usize* length) noexcept {
    if(!out||!length)return CX_EINVAL;*out=nullptr;*length=0;
#if defined(_WIN64)
    unsigned long capacity=256;
    for(;;){
        auto* buffer=static_cast<wchar_t*>(cxcrt_allocate(usize(capacity)*sizeof(wchar_t),alignof(wchar_t)));
        if(!buffer)return CX_ENOMEM;
        const auto used=GetTempPathW(capacity,buffer);
        if(!used){const auto error=os_error(GetLastError());cxcrt_deallocate(buffer);return error;}
        if(used<capacity){*out=buffer;*length=used;return 0;}
        cxcrt_deallocate(buffer);if(used>=32767)return CX_ENAMETOOLONG;capacity=used+1;
    }
#else
    const char* selected=nullptr;
    const char* names[]{"TMPDIR","TMP","TEMP","TEMPDIR"};
    for(const char* name:names){auto* value=getenv(name);if(value&&value[0]){selected=value;break;}}
    if(!selected)selected="/tmp";
    usize size=0;while(selected[size])++size;
    if(size==usize(-1))return CX_ENAMETOOLONG;
    auto* buffer=static_cast<char*>(cxcrt_allocate(size+1,alignof(char)));
    if(!buffer)return CX_ENOMEM;
    for(usize i=0;i<=size;++i)buffer[i]=selected[i];*out=buffer;*length=size;return 0;
#endif
}
#endif
