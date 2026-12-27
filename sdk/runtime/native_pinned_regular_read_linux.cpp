// SPDX-License-Identifier: Apache-2.0
#include "include/cx/native_pinned_regular_read_linux.hpp"
#include "native_descriptor_linux.hpp"

namespace {
using namespace cx::native;
constexpr long nofollow=0400000,cloexec=02000000,path_only=010000000,
               directory=0200000,nonblock=04000;
constexpr int invalid=-22,badfd=-9,io_error=-5,extent_error=-27,interrupted=-4;
struct Stat {
    unsigned long device,inode,links;
    unsigned mode,uid,gid,padding;
    unsigned long special;
    long size,block_size,blocks;
    unsigned long at,an,mt,mn,ct,cn;
    long reserved[3];
};
static_assert(sizeof(Stat)==144&&alignof(Stat)==8&&
              __builtin_offsetof(Stat,mode)==24&&__builtin_offsetof(Stat,size)==48);
bool regular(const Stat& s)noexcept{return (s.mode&0170000)==0100000;}
void copy_meta(const Stat& s,PinnedReadMetadata& m)noexcept{
    m.device=s.device;m.inode=s.inode;m.size=s.size;
    m.executable=(s.mode&0111)!=0;
}
bool component(const char* p,pinned_size n)noexcept{
    if(!p||!n||n>255)return false;
    if((n==1&&p[0]=='.')||(n==2&&p[0]=='.'&&p[1]=='.'))return false;
    for(pinned_size i=0;i<n;++i)if(p[i]==0||p[i]=='/')return false;
    return p[n]==0;
}
int open_at(int parent,const char* path,long flags)noexcept{
    long r;
    do{r=kernel(257,parent,reinterpret_cast<long>(path),flags,0);}while(r==interrupted);
    return cxc_native_descriptor::checked_descriptor_result(r);
}
int stat_fd(int fd,Stat& s)noexcept{
    long r;do{r=kernel(5,fd,reinterpret_cast<long>(&s));}while(r==interrupted);
    return cxc_native_descriptor::checked_descriptor_result(r);
}
void stat_path(int fd,char* out)noexcept{
    constexpr char prefix[]="/proc/self/fd/";
    unsigned n=0;
    for(;prefix[n];++n)out[n]=prefix[n];
    char reversed[10];unsigned count=0;unsigned v=static_cast<unsigned>(fd);
    do{reversed[count++]=char('0'+v%10);v/=10;}while(v);
    while(count)out[n++]=reversed[--count];
    out[n]=0;
}
void close_one(int& fd)noexcept{(void)cxc_native_descriptor::close_owned(fd);}
}
namespace cx::native {
void PinnedReadDirectory::clear()noexcept{close_one(fd_);}
PinnedReadDirectory::~PinnedReadDirectory()noexcept{clear();}
PinnedReadDirectory::PinnedReadDirectory(PinnedReadDirectory&& o)noexcept:fd_(o.fd_){o.fd_=-1;}
PinnedReadDirectory& PinnedReadDirectory::operator=(PinnedReadDirectory&& o)noexcept{
    if(this!=&o){clear();fd_=o.fd_;o.fd_=-1;}return *this;
}
int PinnedReadDirectory::root(PinnedReadWork& w)noexcept{
    clear();++w.path_probes;int f=open_at(-100,"/",path_only|nofollow|directory|cloexec);
    if(f<0)return f;fd_=f;return 0;
}
int PinnedReadDirectory::cwd(PinnedReadWork& w)noexcept{
    clear();++w.path_probes;int f=open_at(-100,".",path_only|nofollow|directory|cloexec);
    if(f<0)return f;fd_=f;return 0;
}
int PinnedReadDirectory::child(const PinnedReadDirectory& parent,const char* p,pinned_size n,PinnedReadWork& w)noexcept{
    if(this==&parent)return invalid;
    clear();if(!parent.valid()||!component(p,n))return invalid;
    ++w.path_probes;int f=open_at(parent.fd_,p,path_only|nofollow|directory|cloexec);
    if(f<0)return f;fd_=f;return 0;
}
void PinnedRegularRead::clear()noexcept{
    close_one(file_);close_one(path_);meta_={};consumed_=0;finished_=false;
}
PinnedRegularRead::~PinnedRegularRead()noexcept{clear();}
PinnedRegularRead::PinnedRegularRead(PinnedRegularRead&& o)noexcept:
    path_(o.path_),file_(o.file_),meta_(o.meta_),consumed_(o.consumed_),finished_(o.finished_){
    o.path_=-1;o.file_=-1;o.meta_={};o.consumed_=0;o.finished_=false;
}
PinnedRegularRead& PinnedRegularRead::operator=(PinnedRegularRead&& o)noexcept{
    if(this!=&o){clear();path_=o.path_;file_=o.file_;meta_=o.meta_;
        consumed_=o.consumed_;finished_=o.finished_;
        o.path_=-1;o.file_=-1;o.meta_={};o.consumed_=0;o.finished_=false;}
    return *this;
}
int PinnedRegularRead::pin(const PinnedReadDirectory& d,const char* p,pinned_size n,PinnedReadWork& w)noexcept{
    clear();if(!d.valid()||!component(p,n))return invalid;
    ++w.path_probes;int f=open_at(d.fd_,p,path_only|nofollow|cloexec);
    if(f<0)return f;path_=f;Stat s{};int r=stat_fd(path_,s);
    if(r<0||!regular(s)||s.size<0){clear();return r<0?r:invalid;}
    copy_meta(s,meta_);return 0;
}
int PinnedRegularRead::open(pinned_size max_bytes,PinnedReadWork& w)noexcept{
    if(path_<0||file_>=0)return badfd;
    // The only symlink followed is our own live kernel descriptor link.
    char name[26];stat_path(path_,name);++w.path_probes;
    int f=open_at(-100,name,nonblock|cloexec);
    if(f<0){clear();return f;}file_=f;Stat s{};int r=stat_fd(file_,s);
    if(r<0||!regular(s)||s.size<0||s.device!=meta_.device||s.inode!=meta_.inode){
        clear();return r<0?r:invalid;
    }
    if(static_cast<pinned_size>(s.size)>max_bytes){clear();return extent_error;}
    copy_meta(s,meta_);close_one(path_);return 0;
}
int PinnedRegularRead::read_exact(void* out,pinned_size n,PinnedReadWork& w)noexcept{
    if(file_<0||finished_)return badfd;
    if((!out&&n)||consumed_>static_cast<pinned_size>(meta_.size)||
       n>static_cast<pinned_size>(meta_.size)-consumed_)return extent_error;
    auto* p=static_cast<unsigned char*>(out);pinned_size done=0;
    while(done<n){
        long r=kernel(0,file_,reinterpret_cast<long>(p+done),static_cast<long>(n-done));
        if(r==interrupted)continue;
        if(r<=0||static_cast<pinned_size>(r)>n-done){int e=r<0?static_cast<int>(r):io_error;clear();return e;}
        done+=static_cast<pinned_size>(r);consumed_+=static_cast<pinned_size>(r);w.bytes+=static_cast<unsigned long long>(r);
    }
    return 0;
}
int PinnedRegularRead::finish(PinnedReadWork& w)noexcept{
    if(file_<0||finished_)return badfd;
    if(consumed_!=static_cast<pinned_size>(meta_.size))return extent_error;
    char extra;long r;do{r=kernel(0,file_,reinterpret_cast<long>(&extra),1);}while(r==interrupted);
    if(r>0)w.bytes+=static_cast<unsigned long long>(r);
    if(r!=0){int e=r<0?static_cast<int>(r):io_error;clear();return e;}
    finished_=true;return 0;
}
int pinned_read_current_image(const PinnedReadMetadata& m,PinnedReadWork& w)noexcept{
    Stat s{};++w.path_probes;long r;
    do{r=kernel(262,-100,reinterpret_cast<long>("/proc/self/exe"),reinterpret_cast<long>(&s),0);}while(r==interrupted);
    if(r<0)return static_cast<int>(r);
    return regular(s)&&s.device==m.device&&s.inode==m.inode?0:invalid;
}
}
