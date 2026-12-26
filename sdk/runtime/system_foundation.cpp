// SPDX-License-Identifier: Apache-2.0
// Bounded synchronous local Linux-x64 resource ABI. No libc/PATH/shell,
// external process discovery, networking or arbitrary raw syscall export.
#include "kernel.hpp"
// Keep helper definitions TU-local in the selected archive. The public
// C ABI below is the only exported descriptor surface; no weak/COMDAT
// helper definitions needed by another object. The same source header is
// used by the actual driver Redirect.
namespace {
#include "native_descriptor_linux.hpp"
}
#include "../native-minimal/system/include/cxc/system.h"
namespace {
constexpr int invalid=-22,overflow=-75,missing=-2,linked=-40,timeout=-110;
constexpr long at_cwd=-100, nofollow=0400000, cloexec=02000000, nonblock=04000;
constexpr long directory=0200000, regular_mode=0100000, directory_mode=0040000, mode_mask=0170000;
struct KernelStat {unsigned long dev,ino,links;unsigned mode,uid,gid,pad;
    unsigned long special;long size,block_size,blocks;
    unsigned long at,an,mt,mn,ct,cn;long reserved[3];};
struct PollFd {int fd;short events,revents;};
struct TimeSpec {long sec,nsec;};
static_assert(sizeof(KernelStat)==144 && sizeof(PollFd)==8 && sizeof(TimeSpec)==16);

bool letter(char c) noexcept {return (c>='a'&&c<='z')||(c>='A'&&c<='Z');}
bool digit(char c) noexcept {return c>='0'&&c<='9';}
int length(const char* s,unsigned limit) noexcept {
    if(!s)return invalid;
    for(unsigned i=0;i<=limit;++i)if(!s[i])return int(i);
    return overflow;
}
bool key_char(char c,bool first) noexcept {return letter(c)||c=='_'||(!first&&digit(c));}
bool leaf(const char* s,bool dot=false) noexcept {
    const int n=length(s,63);if(n<=0)return false;
    if(n==1&&s[0]=='.')return dot;
    if(n==2&&s[0]=='.'&&s[1]=='.')return false;
    for(int i=0;i<n;++i)if(!(letter(s[i])||digit(s[i])||s[i]=='_'||s[i]=='-'||s[i]=='.'))return false;
    return true;
}
bool same(const char* a,const char* b) noexcept {
    for(unsigned i=0;i<=63;++i) {if(a[i]!=b[i])return false;if(!a[i])return true;}
    return false;
}
long dir_check(int fd) noexcept {
    if(fd<0)return invalid;
    KernelStat s;
    const long r=kernel(5,fd,reinterpret_cast<long>(&s));
    if(r<0)return r;
    return (s.mode&mode_mask)==directory_mode?0:invalid;
}
long regular_status(int fd,const char* name) noexcept {
    KernelStat s;
    const long r=kernel(262,fd,reinterpret_cast<long>(name),reinterpret_cast<long>(&s),0x100);
    if(r<0)return r;
    if((s.mode&mode_mask)==0120000)return linked;
    return (s.mode&mode_mask)==regular_mode?0:invalid;
}
long checked_open(int fd,const char* name,long flags,int permission=0) noexcept {
    return kernel(257,fd,reinterpret_cast<long>(name),flags,permission);
}
long release(long fd) noexcept {return fd<0?0:kernel(3,fd);}
int env_key_length(const char* record) noexcept {
    int n=length(record,63);if(n<=0)return invalid;
    int k=0;
    while(k<n&&record[k]!='=') {if(!key_char(record[k],k==0))return invalid;++k;}
    return k>0&&k<n?k:invalid;
}
bool equal_key(const char* a,int an,const char* b,int bn) noexcept {
    if(an!=bn)return false;
    for(int i=0;i<an;++i)if(a[i]!=b[i])return false;
    return true;
}
bool validate_env(const char* const* env,unsigned count) noexcept {
    if(count>8||(!env&&count))return false;
    for(unsigned i=0;i<count;++i) {
        const int n=env_key_length(env[i]);if(n<0)return false;
        for(unsigned j=0;j<i;++j)
            if(equal_key(env[i],n,env[j],env_key_length(env[j])))return false;
    }
    return true;
}
long now_ms() noexcept {
    TimeSpec t;
    long r=kernel(228,1,reinterpret_cast<long>(&t));
    if(r<0)return r;
    return t.sec*1000+t.nsec/1000000;
}
long remaining(long deadline) noexcept {const long n=now_ms();return n<0?n:deadline>n?deadline-n:0;}
long wait_child(long pid,int* status,bool nonblocking) noexcept {
    for(unsigned i=0;i<8;++i) {
        const long r=kernel(61,pid,reinterpret_cast<long>(status),nonblocking?1:0,0);
        if(r!=-4)return r;
    }
    return -4;
}
void stop_child(long pid) noexcept {
    if(pid<=0)return;
    (void)kernel(62,pid,9);
    int status;
    // Bounded retry of interrupt; no other child process is ever targeted.
    while(wait_child(pid,&status,false)==-4) {}
}
void child_failure(int fd,long error) noexcept {
    const int value=int(error<0?error:-5);
    (void)kernel(1,fd,reinterpret_cast<long>(&value),sizeof(value));
    (void)kernel(60,127);
    // Kernel exit does not return.
    for(;;){}
}
}
extern "C" int cx_sys_fs_open_dir(const char* name) noexcept {
    if(!leaf(name,true))return invalid;
    return int(checked_open(at_cwd,name,directory|nofollow|cloexec));
}
extern "C" int cx_sys_fs_open_read(int fd,const char* name) noexcept {
    if(!leaf(name))return invalid;
    long r=dir_check(fd);if(r<0)return int(r);
    long file=checked_open(fd,name,nofollow|cloexec|nonblock);if(file<0)return int(file);
    KernelStat st; r=kernel(5,file,reinterpret_cast<long>(&st));
    if(r<0||(st.mode&mode_mask)!=regular_mode){release(file);return int(r<0?r:invalid);}
    return int(file);
}
extern "C" int cx_sys_fs_open_exclusive(int fd,const char* name) noexcept {
    if(!leaf(name))return invalid;
    const long r=dir_check(fd);if(r<0)return int(r);
    return int(checked_open(fd,name,1|0100|0200|nofollow|cloexec,0600));
}
extern "C" int cx_sys_fs_read(int fd,unsigned char* out,unsigned cap) noexcept {
    if(fd<0||cap>64||(!out&&cap))return invalid;
    for(unsigned i=0;i<8;++i){long r=kernel(0,fd,reinterpret_cast<long>(out),cap);if(r!=-4)return int(r);}
    return -4;
}
extern "C" int cx_sys_fs_write(int fd,const unsigned char* in,unsigned size) noexcept {
    if(fd<0||size>64||(!in&&size))return invalid;
    for(unsigned i=0;i<8;++i){long r=kernel(1,fd,reinterpret_cast<long>(in),size);if(r!=-4)return int(r);}
    return -4;
}
extern "C" int cx_sys_fs_sync(int fd) noexcept {
    if(fd<0)return invalid;
    for(unsigned i=0;i<8;++i){long r=kernel(74,fd);if(r!=-4)return int(r);}
    return -4;
}
extern "C" int cx_sys_fs_close(int fd) noexcept {return fd<0?invalid:int(release(fd));}
extern "C" int cx_sys_fd_duplicate(int fd) noexcept {return cxc_native_descriptor::duplicate_cloexec(fd);}
extern "C" int cx_sys_fd_replace(int from,int to) noexcept {return cxc_native_descriptor::replace(from,to);}
extern "C" int cx_sys_fd_flags(int fd) noexcept {return cxc_native_descriptor::flags(fd);}
extern "C" int cx_sys_fd_close_owned(int* fd) noexcept {
    return fd?cxc_native_descriptor::close_owned(*fd):invalid;
}
extern "C" int cx_sys_fs_rename(int fd,const char* from,const char* to) noexcept {
    if(!leaf(from)||!leaf(to)||same(from,to))return invalid;
    long r=dir_check(fd);if(r<0)return int(r);
    r=regular_status(fd,from);if(r<0)return int(r);
    r=regular_status(fd,to);if(r<0&&r!=missing)return int(r);
    // Caller exclusively owns the directory's mutation policy. Atomic
    // same-directory rename, no claim of concurrent hostile-dir defense.
    return int(kernel(264,fd,reinterpret_cast<long>(from),fd,reinterpret_cast<long>(to)));
}
extern "C" int cx_sys_fs_unlink(int fd,const char* name) noexcept {
    if(!leaf(name))return invalid;
    long r=dir_check(fd);if(r<0)return int(r);
    r=regular_status(fd,name);if(r<0)return int(r);
    return int(kernel(263,fd,reinterpret_cast<long>(name),0));
}
extern "C" int cx_sys_env_get(const char* const* env,const char* key,unsigned char* out,unsigned cap) noexcept {
    if(!env||(!out&&cap)||cap>64)return invalid;
    const int k=length(key,63);if(k<=0)return invalid;
    for(int i=0;i<k;++i)if(!key_char(key[i],i==0))return invalid;
    unsigned count=0;while(count<8&&env[count])++count;
    if(env[count]||!validate_env(env,count))return invalid;
    for(unsigned i=0;i<count;++i){
        const int n=env_key_length(env[i]);
        if(!equal_key(key,k,env[i],n))continue;
        const char* value=env[i]+n+1;const int v=length(value,63);
        if(v<0||unsigned(v)>cap)return overflow;
        for(int j=0;j<v;++j)out[j]=static_cast<unsigned char>(value[j]);
        return v;
    }
    return missing;
}
extern "C" int cx_sys_run_task(int dir,const char* executable,const char* argument,
    const char* const* env,unsigned count,unsigned char* output,unsigned cap,
    int* exit_code,int* term_signal,unsigned* captured) noexcept {
    if(!exit_code||!term_signal||!captured)return invalid;
    *exit_code=-1;*term_signal=0;*captured=0;
    if(!leaf(executable)||cap>64||(!output&&cap)||(argument&&length(argument,63)<0)||!validate_env(env,count))
        return invalid;
    long r=dir_check(dir);if(r<0)return int(r);
    const long file=checked_open(dir,executable,nofollow|cloexec|nonblock);
    if(file<0)return int(file);
    KernelStat st;
    r=kernel(5,file,reinterpret_cast<long>(&st));
    if(r<0||(st.mode&mode_mask)!=regular_mode||!(st.mode&0111)||(st.mode&06000)||file<3) {
        release(file);return int(r<0?r:invalid);
    }
    // Only a regular, executable, non-setid native x86-64 ET_EXEC
    // selected by the caller inside its task directory; no interpreter
    // script/PATH/shell fallback. Actual kernel still validates the image.
    unsigned char elf[64];
    r=kernel(17,file,reinterpret_cast<long>(elf),64,0);
    if(r!=64||elf[0]!=127||elf[1]!='E'||elf[2]!='L'||elf[3]!='F'||elf[4]!=2||elf[5]!=1||
       elf[16]!=2||elf[17]!=0||elf[18]!=62||elf[19]!=0) {
        release(file);return int(r<0?r:-8);
    }
    const long start=now_ms();if(start<0){release(file);return int(start);}
    const long deadline=start+2000;
    const char* argv[3];argv[0]=executable;argv[1]=argument;argv[2]=nullptr;
    const char* envp[9];for(unsigned i=0;i<count;++i)envp[i]=env[i];envp[count]=nullptr;
    int stream[2],errors[2];
    r=kernel(293,reinterpret_cast<long>(stream),cloexec);
    if(r<0){release(file);return int(r);}
    r=kernel(293,reinterpret_cast<long>(errors),cloexec);
    if(r<0){release(file);release(stream[0]);release(stream[1]);return int(r);}
    if(stream[0]<3||stream[1]<3||errors[0]<3||errors[1]<3) {
        release(file);release(stream[0]);release(stream[1]);release(errors[0]);release(errors[1]);return -9;
    }
    const long pid=kernel(57);
    if(pid==0) {
        release(stream[0]);release(errors[0]);release(0);
        r=kernel(33,stream[1],1);if(r<0)child_failure(errors[1],r);
        r=kernel(33,stream[1],2);if(r<0)child_failure(errors[1],r);
        release(stream[1]);
        r=kernel(322,file,reinterpret_cast<long>(""),reinterpret_cast<long>(argv),
                 reinterpret_cast<long>(envp),0x1000);
        child_failure(errors[1],r);
    }
    release(file);release(stream[1]);release(errors[1]);
    if(pid<0){release(stream[0]);release(errors[0]);return int(pid);}
    int result=0,status;bool reaped=false;
    unsigned char scratch[65];
    for(;;) {
        const long left=remaining(deadline);if(left<=0){result=int(left<0?left:timeout);break;}
        PollFd p;p.fd=stream[0];p.events=1;p.revents=0;
        r=kernel(7,reinterpret_cast<long>(&p),1,left);
        if(r==-4)continue;
        if(r<=0){result=int(r<0?r:timeout);break;}
        if(p.revents&0x20){result=-9;break;}
        r=kernel(0,stream[0],reinterpret_cast<long>(scratch),cap-*captured+1);
        if(r==-4)continue;
        if(r<0){result=int(r);break;}if(r==0)break;
        const unsigned bytes=unsigned(r);
        const unsigned avail=cap-*captured;
        const unsigned take=bytes>avail?avail:bytes;
        for(unsigned i=0;i<take;++i)output[*captured+i]=scratch[i];
        *captured+=take;
        if(bytes>avail){result=overflow;break;}
    }
    release(stream[0]);
    if(!result)for(;;) {
        r=wait_child(pid,&status,true);
        if(r==pid){reaped=true;break;}
        if(r<0&&r!=-4){result=int(r);break;}
        const long left=remaining(deadline);if(left<=0){result=int(left<0?left:timeout);break;}
        (void)kernel(7,0,0,left<10?left:10);
    }
    if(!reaped)stop_child(pid);
    if(!result) {
        int child_error;
        r=kernel(0,errors[0],reinterpret_cast<long>(&child_error),sizeof(child_error));
        if(r==sizeof(child_error))result=child_error;
        else if(r!=0)result=int(r<0?r:-5);
        if(!result) {
            int sig=status&127;
            if(sig==0)*exit_code=(status>>8)&255;
            else if(sig!=127)*term_signal=sig;
            else result=-5;
        }
    }
    release(errors[0]);return result;
}
