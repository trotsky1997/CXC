// SPDX-License-Identifier: Apache-2.0
#include <cerrno>
#include <csignal>
#include <sys/random.h>
#include <sys/wait.h>
#include <unistd.h>

#if !__STDC_HOSTED__
// A test child only. Use the same internal single-threaded fork/exit path
// as the CXC component launcher, without exposing fork in the selected API.
#include <kernel.hpp>
#endif

namespace {
volatile std::sig_atomic_t observed=0;
void note(int sig) { observed=sig; }
pid_t child_process() {
#if __STDC_HOSTED__
    return ::fork();
#else
    return static_cast<pid_t>(kernel(57));
#endif
}
[[noreturn]] void leave(int status) {
#if __STDC_HOSTED__
    ::_exit(status);
#else
    (void)kernel(60,status);
    for(;;) {}
#endif
}
}

int main() {
    unsigned char bytes[32]={};
    if(::getrandom(bytes,sizeof(bytes),0)!=sizeof(bytes))return 1;
    if(::getrandom(bytes,0,0)!=0)return 2;
    if(::getrandom(bytes,sizeof(bytes),0x80000000U)!=-1 || errno!=EINVAL)return 3;
    auto old=std::signal(SIGUSR1,note);
    if(old==SIG_ERR)return 4;
    if(std::raise(SIGUSR1)!=0 || observed!=SIGUSR1)return 5;
    observed=0;
    if(::kill(::getpid(),SIGUSR1)!=0 || observed!=SIGUSR1)return 6;
    if(std::signal(SIGUSR1,SIG_IGN)!=note)return 7;
    observed=0;
    if(std::raise(SIGUSR1)!=0 || observed)return 8;
    if(std::signal(SIGUSR1,old)!=SIG_IGN)return 9;
    if(std::signal(SIGKILL,note)!=SIG_ERR || errno!=EINVAL)return 10;
    if(std::signal(0,note)!=SIG_ERR || errno!=EINVAL)return 11;
    int status=-1;
    if(::waitpid(-1,&status,WNOHANG)!=-1 || errno!=ECHILD)return 12;
    auto pid=child_process();
    if(pid<0)return 13;
    if(!pid)leave(37);
    if(::waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)!=37 || WIFSIGNALED(status))return 14;
    pid=child_process();
    if(pid<0)return 15;
    if(!pid) {
        if(::kill(::getpid(),SIGSTOP)!=0)leave(55);
        if(::kill(::getpid(),SIGKILL)!=0)leave(56);
        leave(57);
    }
    if(::waitpid(pid,&status,WUNTRACED)!=pid || !WIFSTOPPED(status) || WSTOPSIG(status)!=SIGSTOP)return 16;
    if(::waitpid(pid,&status,WNOHANG)!=0)return 17;
    if(::kill(pid,SIGCONT)!=0)return 18;
    if(::waitpid(pid,&status,0)!=pid || !WIFSIGNALED(status) || WTERMSIG(status)!=SIGKILL || WCOREDUMP(status))return 19;
    if(!WIFCONTINUED(65535) || WIFSIGNALED(65535) || WIFSTOPPED(65535))return 20;
    return 42;
}
