// SPDX-License-Identifier: Apache-2.0
#include "include/cx/native_spawn_actions.hpp"
struct pollfd;
extern "C" long cx_linux_poll(pollfd* entries,unsigned long count,int timeout) noexcept {
    return kernel(7,reinterpret_cast<long>(entries),count,timeout);
}
namespace {
using cx::native::spawn_detail::action;
using cx::native::spawn_detail::operation;

// Keep the setup-error descriptor above stdio and out of the action list.
// A dup2 from a closed fd must fail even if pipe2 selected that fd.
bool conflict(const action* actions,int fd) noexcept {
    if(fd<3)return true;
    for(auto* a=actions;a;a=a->next)
        if(a->fd==fd || (a->op==operation::duplicate && a->argument==fd))return true;
    return false;
}
long reserve_writer(const action* actions,int original) noexcept {
    long writer=original;
    while(conflict(actions,static_cast<int>(writer))) {
        const long candidate=kernel(72,writer,1030,writer<3 ? 3 : writer+1);
        if(writer!=original)(void)kernel(3,writer);
        if(candidate<0)return candidate;
        writer=candidate;
    }
    return writer;
}

long redirect(int from,int to) noexcept {
    if(from!=to)return kernel(33,from,to);
    const long flags=kernel(72,from,1);
    if(flags<0)return flags;
    return kernel(72,from,2,flags&~1L);
}
long apply_actions(const action* actions) noexcept {
    for(auto* a=actions;a;a=a->next) {
        long rc=0;
        if(a->op==operation::duplicate)rc=redirect(a->fd,a->argument);
        else if(a->op==operation::change_directory)rc=kernel(80,reinterpret_cast<long>(a->path));
        else if(a->op==operation::open_fd) {
            (void)kernel(3,a->fd);
            const long opened=kernel(257,-100,reinterpret_cast<long>(a->path),a->argument,a->mode);
            if(opened<0)return opened;
            if(opened!=a->fd) {
                rc=kernel(33,opened,a->fd);
                (void)kernel(3,opened);
            }
        } else if(a->op==operation::close_fd) {
            rc=kernel(3,a->fd);
            if(rc==-9)rc=0;
        } else return -22;
        if(rc<0)return rc;
    }
    return 0;
}

// A forked child cannot safely enter the parent's C++ handlers. Preserve
// ignored signals, reset caught ones and restore the caller's signal mask
// before exec. No allocator, buffered I/O, mutex or exception is used here.
long reset_handlers() noexcept {
    LinuxAction initial{nullptr,0,nullptr,0};
    for(int n=1;n<=64;++n) {
        if(n==9 || n==19)continue;
        LinuxAction current;
        auto rc=kernel(13,n,0,reinterpret_cast<long>(&current),8);
        if(rc<0)return rc;
        if(current.handler && current.handler!=reinterpret_cast<LinuxHandler>(1L)) {
            rc=kernel(13,n,reinterpret_cast<long>(&initial),0,8);
            if(rc<0)return rc;
        }
    }
    return 0;
}
long execute_candidate(const char* program,const char* search,char* const* args,char* const* env) noexcept {
    unsigned long length=0;
    while(program[length]) {
        if(program[length]=='/')search=nullptr;
        if(++length>=4096)return -36;
    }
    if(!search)return kernel(59,reinterpret_cast<long>(program),reinterpret_cast<long>(args),reinterpret_cast<long>(env));
    // Search the parent's PATH in the child's final working directory.
    // Empty components mean the current directory. Never invoke a shell.
    long missing=-2;
    char candidate[4096];
    for(;;) {
        const char* end=search;
        while(*end && *end!=':')++end;
        const auto part=static_cast<unsigned long>(end-search);
        if(part+length+(part?1:0)<sizeof(candidate)) {
            unsigned long at=0;
            while(at<part){candidate[at]=search[at];++at;}
            if(part)candidate[at++]='/';
            for(unsigned long i=0;i<=length;++i)candidate[at+i]=program[i];
            const long rc=kernel(59,reinterpret_cast<long>(candidate),reinterpret_cast<long>(args),reinterpret_cast<long>(env));
            if(rc==-13)missing=-13;
            else if(rc!=-2 && rc!=-20)return rc;
        }
        if(!*end)return missing;
        search=end+1;
    }
}
[[noreturn]] void failed_launch(long writer,long error) noexcept {
    long done;
    do {done=kernel(1,writer,reinterpret_cast<long>(&error),sizeof(error));} while(done==-4);
    (void)kernel(60,127);
    for(;;){}
}
long launch_child(const char* program,const char* search,const action* actions,
                  char* const* args,char* const* env,int reader,long writer) noexcept {
    const unsigned long blocked=~0UL;
    unsigned long original;
    long rc=kernel(14,2,reinterpret_cast<long>(&blocked),reinterpret_cast<long>(&original),8);
    if(rc<0)return rc;
    const long pid=kernel(57);
    if(pid==0) {
        (void)kernel(3,reader);
        rc=reset_handlers();
        if(rc>=0)rc=apply_actions(actions);
        if(rc>=0)rc=kernel(14,2,reinterpret_cast<long>(&original),0,8);
        if(rc>=0)rc=execute_candidate(program,search,args,env);
        failed_launch(writer,rc);
    }
    (void)kernel(14,2,reinterpret_cast<long>(&original),0,8);
    return pid;
}
}
extern "C" long cx_linux_spawn(const char* program,const char* search,const action* actions,
                               char* const* args,char* const* env) noexcept {
    if(!program || !args)return -22;
    int ends[2];
    const long opened=kernel(293,reinterpret_cast<long>(ends),02000000);
    if(opened<0)return opened;
    const long writer=reserve_writer(actions,ends[1]);
    if(writer!=ends[1])(void)kernel(3,ends[1]);
    if(writer<0){(void)kernel(3,ends[0]);return writer;}
    const long pid=launch_child(program,search,actions,args,env,ends[0],writer);
    (void)kernel(3,writer);
    if(pid<0){(void)kernel(3,ends[0]);return pid;}
    // A successful exec closes the private writer. Setup failures send a
    // single atomic word and exit, and must be reaped before returning.
    long failure;
    long bytes;
    do {bytes=kernel(0,ends[0],reinterpret_cast<long>(&failure),sizeof(failure));} while(bytes==-4);
    (void)kernel(3,ends[0]);
    if(bytes==0)return pid;
    long waited;
    do {waited=kernel(61,pid,0,0,0);}while(waited==-4);
    if(bytes<0)return bytes;
    return bytes==sizeof(failure) && failure<0 ? failure : -5;
}
