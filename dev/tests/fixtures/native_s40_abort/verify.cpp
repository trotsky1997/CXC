// SPDX-License-Identifier: Apache-2.0
#include <cstdlib>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include "kernel.hpp"

int child_fd=-1;
void report(int n) {
    const char c='A';
    if (n!=SIGABRT || write(child_fd,&c,1)!=1) _exit(60);
}
int verify(int mode) {
    int channel[2];
    if (pipe(channel)) return 1;
    auto pid=fork();
    if (pid<0) return 2;
    if (!pid) {
        close(channel[0]);
        child_fd=channel[1];
        if (mode==1 && signal(SIGABRT,SIG_IGN)==SIG_ERR) _exit(61);
        if (mode>=2 && signal(SIGABRT,report)==SIG_ERR) _exit(62);
        if (mode==3) {
            unsigned long mask=1UL<<(SIGABRT-1);
            if (kernel(14,0,reinterpret_cast<long>(&mask),0,sizeof(mask))) _exit(63);
        }
        std::abort();
    }
    close(channel[1]);
    int status=0;
    if (waitpid(pid,&status,0)!=pid || !WIFSIGNALED(status) || WTERMSIG(status)!=SIGABRT) return 3;
    char bytes[2]{};
    const auto count=read(channel[0],bytes,2);
    close(channel[0]);
    if (mode>=2) return count==1 && bytes[0]=='A' ? 0 : 4;
    return count==0 ? 0 : 5;
}
int main() {
    for (int i=0;i<4;++i) if (int error=verify(i)) return 10*i+error;
    return 42;
}
