#define CX_FS_PERMISSIONS_NATIVE_ONLY 1
// SPDX-License-Identifier: Apache-2.0
#include "include/cx/filesystem_permissions.hpp"
#include "include/cx/filesystem_native.hpp"
#include "include/cx/errno.hpp"

#if defined(_WIN64)
extern "C" {
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t*,unsigned long,unsigned long,void*,unsigned long,unsigned long,void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) unsigned long __stdcall GetLastError();
__declspec(dllimport) int __stdcall GetFileInformationByHandleEx(void*,int,void*,unsigned long);
__declspec(dllimport) int __stdcall SetFileInformationByHandle(void*,int,void*,unsigned long);
}
#elif defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
#else
#error "filesystem permissions requires Linux x86-64 or Windows64"
#endif

namespace {
#if defined(_WIN64)
int permission_os_error(unsigned long value) noexcept {
    switch(value){
    case 2:case 3:return CX_ENOENT;
    case 4:return CX_EMFILE;
    case 5:case 32:case 33:return CX_EACCES;
    case 6:return CX_EBADF;
    case 8:case 14:return CX_ENOMEM;
    case 19:return CX_EROFS;
    case 50:case 120:return CX_ENOSYS;
    case 87:case 123:return CX_EINVAL;
    case 206:return CX_ENAMETOOLONG;
    case 267:return CX_ENOTDIR;
    case 1921:return CX_ELOOP;
    default:return CX_EIO;
    }
}
struct basic_info {
    long long creation,access,write,change;
    unsigned long attributes;
};
int change_windows(const cx_fs_char* p,__SIZE_TYPE__ size,unsigned requested,unsigned operation,bool nofollow) noexcept {
    if(!p)return CX_EINVAL;for(__SIZE_TYPE__ i=0;i<size;++i)if(!p[i])return CX_EINVAL;if(p[size])return CX_EINVAL;
    if(!size)return CX_ENOENT;
    if(size>32766)return CX_ENAMETOOLONG;
    // Open the final reparse point itself when requested. Other components
    // are resolved normally by the operating system.
    void* file=CreateFileW(p,0x180,7,nullptr,3,
        0x02000000UL|(nofollow?0x00200000UL:0),nullptr);
    if(file==reinterpret_cast<void*>(~__SIZE_TYPE__(0)))return permission_os_error(GetLastError());
    basic_info info{};
    int result=0;
    // FileBasicInfo = 0. Zero timestamps leave existing timestamps intact.
    if(!GetFileInformationByHandleEx(file,0,&info,sizeof(info)))result=permission_os_error(GetLastError());
    else {
        // Windows exposes a read-only attribute, not independent POSIX mode
        // bits. Read and execute bits are synthesized by cx_fs_status.
        // Any requested write bit denotes the read-only attribute. Reject
        // special bits and changes to the synthesized read/execute bits.
        const unsigned fixed=0444|((info.attributes&0x10)?0111:0);
        const unsigned writes=requested&0222;
        if(requested&07000)result=CX_ENOSYS;
        else if((operation==1 && (requested&0555)!=fixed) ||
                (operation==2 && (requested&0555&~fixed)) ||
                (operation==4 && (requested&0555&fixed)))result=CX_ENOSYS;
        else {
            bool readonly=(info.attributes&1)!=0;
            if(operation==1)readonly=!writes;
            else if(writes)readonly=operation==4;
            unsigned long attributes=info.attributes;
            if(readonly)attributes|=1;else attributes&=~1UL;
            if(attributes!=info.attributes){
                // FILE_ATTRIBUTE_NORMAL is valid only by itself.
                if(attributes&~0x80UL)attributes&=~0x80UL;
                if(!attributes)attributes=0x80;
                basic_info update{};update.attributes=attributes;
                if(!SetFileInformationByHandle(file,0,&update,sizeof(update)))result=permission_os_error(GetLastError());
            }
        }
    }
    if(!CloseHandle(file)&&!result)result=permission_os_error(GetLastError());
    return result;
}
#else
int linux_result(long result) noexcept {
    return result<0?cx_errno_from_os(-result):0;
}
int change_linux(const cx_fs_char* p,__SIZE_TYPE__ size,unsigned requested,unsigned operation,bool nofollow) noexcept {
    if(!p)return CX_EINVAL;for(__SIZE_TYPE__ i=0;i<size;++i)if(!p[i])return CX_EINVAL;if(p[size])return CX_EINVAL;
    unsigned mode=requested;
    if(operation!=1){
        cx_fs_info info{};
        if(int error=cx_fs_status(p,size,!nofollow,&info))return error;
        mode=operation==2?(info.permissions|requested):(info.permissions&~requested);
    }
    mode&=07777;
    if(nofollow){
        // fchmodat2 supports AT_SYMLINK_NOFOLLOW. Never fall back to a
        // following chmod on kernels or filesystems lacking this operation.
        return linux_result(kernel(452,-100,reinterpret_cast<long>(p),mode,0x100));
    }
    return linux_result(kernel(90,reinterpret_cast<long>(p),mode));
}
#endif
}

extern "C" int cx_fs_permissions(const cx_fs_char* p,__SIZE_TYPE__ size,unsigned bits,unsigned flags) noexcept {
    const unsigned operation=flags&7;
    if((flags&~15U)||(operation!=1&&operation!=2&&operation!=4)||(bits&~07777U))return CX_EINVAL;
#if defined(_WIN64)
    return change_windows(p,size,bits,operation,(flags&8)!=0);
#else
    return change_linux(p,size,bits,operation,(flags&8)!=0);
#endif
}
