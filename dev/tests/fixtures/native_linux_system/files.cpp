// SPDX-License-Identifier: Apache-2.0
#include <dlfcn.h>
#include <elf.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/syscall.h>
#include <sys/user.h>
#include <unistd.h>
#include <cerrno>

int main() {
    static_assert(sizeof(Elf64_Ehdr)==64 && sizeof(Elf64_Phdr)==56);
    static_assert(sizeof(user_regs_struct)==216 && sizeof(siginfo_t)==128);
    static_assert(__builtin_offsetof(siginfo_t,si_code)==8);
    void* current=dlopen(nullptr,RTLD_NOW|RTLD_LOCAL);
    if(!current || !dlsym(current,"__environ") || dlclose(current)!=0)return 1;
    int root=open(".",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(root<0)return 2;
    if(syscall(SYS_renameat2,root,"old",root,"new",1u)!=-1 || errno!=EEXIST)return 3;
    if(syscall(SYS_renameat2,root,"old",root,"new",2u)!=0)return 4;
    if(syscall(SYS_renameat2,root,"old",root,"last",1u)!=0)return 5;
    if(unlinkat(root,"empty",AT_REMOVEDIR)!=0 || unlinkat(root,"empty",AT_REMOVEDIR)!=-1 ||
       errno!=ENOENT || close(root)!=0)return 6;
    if(execl("./does-not-exist","missing","a","b",static_cast<char*>(nullptr))!=-1 ||
       errno!=ENOENT)return 7;
    if(usleep(1000))return 8;
    return 42;
}
