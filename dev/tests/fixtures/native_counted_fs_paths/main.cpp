// SPDX-License-Identifier: Apache-2.0
#if defined(CX_NATIVE_INSTALLED_FS_PATHS)
#include <cx/filesystem_path_native.hpp>
#else
#include "../../../../sdk/runtime/include/cx/filesystem_path_native.hpp"
#endif
#include <cx/errno.hpp>
using usize=__SIZE_TYPE__;
static usize length(const char* s) noexcept{usize n=0;while(s[n])++n;return n;}
static bool exact(const char* s,usize n,const char* want) noexcept{
    if(!s||n!=length(want)||s[n])return false;
    for(usize i=0;i<n;++i)if(s[i]!=want[i])return false;
    return true;
}
static bool joined(const char* s,usize n,const char* base,const char* tail) noexcept{
    const usize a=length(base),b=length(tail);
    if(!s||n!=a+1+b||s[n]||s[a]!='/')return false;
    for(usize i=0;i<a;++i)if(s[i]!=base[i])return false;
    for(usize i=0;i<b;++i)if(s[a+1+i]!=tail[i])return false;
    return true;
}
static bool zero(const cx_fs_info& s) noexcept{
    return !s.type&&!s.permissions&&!s.size&&!s.links&&!s.device&&!s.inode&&!s.modified_seconds&&!s.modified_nanoseconds;
}
int main(int argc,char** argv){
    if(argc!=3)return 1;
    const char* root=argv[1];const char* deep=argv[2];
    char* p=nullptr;usize n=0;
    if(cx_fs_current_path(&p,&n)||!exact(p,n,root))return 2;
    cx_fs_free(p);
    cx_fs_info info{},follow{},link{};
    if(cx_fs_status("leaf.bin",8,true,&info)||info.type!=CX_FS_REGULAR||
       info.size!=4294967303ull||info.links!=2||info.permissions!=0600||
       info.modified_seconds!=2200000000ll||info.modified_nanoseconds!=123456789u||
       !info.device||!info.inode)return 3;
    if(cx_fs_status("leaf-link",9,true,&follow)||follow.type!=CX_FS_REGULAR||
       follow.device!=info.device||follow.inode!=info.inode||follow.size!=info.size)return 4;
    if(cx_fs_status("leaf-link",9,false,&link)||link.type!=CX_FS_SYMLINK||
       link.inode==info.inode||link.size!=8)return 5;
    follow=info;if(cx_fs_status("dangling",8,true,&follow)!=CX_ENOENT||!zero(follow))return 6;
    if(cx_fs_status("dangling",8,false,&link)||link.type!=CX_FS_SYMLINK)return 7;
    follow=info;if(cx_fs_status("leaf.bin/child",14,true,&follow)!=CX_ENOTDIR||!zero(follow))return 8;
    const char malformed[]={'a',0,'b',0};
    const char nonterminated[]={'a','x'};
    follow=info;if(cx_fs_status(malformed,3,true,&follow)!=CX_EINVAL||!zero(follow))return 9;
    follow=info;if(cx_fs_status(nonterminated,1,true,&follow)!=CX_EINVAL||!zero(follow))return 10;
    follow=info;if(cx_fs_status("x",1048577,true,&follow)!=CX_ENAMETOOLONG||!zero(follow))return 11;
    if(cx_fs_status("leaf.bin",8,true,nullptr)!=CX_EINVAL)return 12;
    if(cx_fs_absolute("leaf.bin",8,&p,&n)||!joined(p,n,root,"leaf.bin"))return 13;
    cx_fs_free(p);
    if(cx_fs_canonical("leaf-link",9,&p,&n)||!joined(p,n,root,"leaf.bin"))return 14;
    cx_fs_free(p);
    n=11;if(cx_fs_canonical(malformed,3,&p,&n)!=CX_EINVAL||p||n)return 15;
    n=11;if(cx_fs_canonical("missing",7,&p,&n)!=CX_ENOENT||p||n)return 16;
    if(cx_fs_canonical(deep,length(deep),&p,&n)||!exact(p,n,deep)||n<=256)return 17;
    cx_fs_free(p);
    if(cx_fs_set_current_path(deep,length(deep)))return 18;
    if(cx_fs_current_path(&p,&n)||!exact(p,n,deep)||n<=256)return 19;
    cx_fs_free(p);
    if(cx_fs_status(".",1,true,&follow)||follow.type!=CX_FS_DIRECTORY)return 20;
    if(cx_fs_absolute("leaf",4,&p,&n)||!joined(p,n,deep,"leaf"))return 21;
    cx_fs_free(p);
    if(cx_fs_set_current_path("missing",7)!=CX_ENOENT)return 22;
    if(cx_fs_current_path(&p,&n)||!exact(p,n,deep))return 23;
    cx_fs_free(p);
    if(cx_fs_set_current_path(root,length(root)))return 24;
    if(cx_fs_current_path(&p,&n)||!exact(p,n,root))return 25;
    cx_fs_free(p);cx_fs_free(nullptr);
    return 42;
}
