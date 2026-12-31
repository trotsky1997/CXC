// SPDX-License-Identifier: Apache-2.0
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/inotify.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

int watch(){
    const int fd=::inotify_init1(IN_CLOEXEC|IN_NONBLOCK);
    if(fd<0 || ::fcntl(fd,F_GETFD)!=FD_CLOEXEC || !(::fcntl(fd,F_GETFL)&O_NONBLOCK))return 11;
    const unsigned flags=IN_CREATE|IN_CLOSE_WRITE|IN_ATTRIB|IN_MOVED_FROM|IN_MOVED_TO|IN_DELETE|
                        IN_ONLYDIR|IN_DONT_FOLLOW|IN_MOVE_SELF|IN_DELETE_SELF;
    if(::inotify_add_watch(fd,"absent",flags)!=-1 || errno!=ENOENT)return 12;
    if(::inotify_add_watch(fd,"alias",flags)!=-1 || errno!=ENOTDIR)return 13;
    const int wd=::inotify_add_watch(fd,"watch",flags);
    if(wd<0)return 14;
    alignas(inotify_event) char bytes[8192];
    if(::read(fd,bytes,sizeof(bytes))>=0 || errno!=EAGAIN)return 15;
    int out=::open("watch/item",O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(out<0 || ::write(out,"item",4)!=4 || ::close(out) || ::unlink("watch/item"))return 16;
    pollfd descriptor{fd,POLLIN,0};
    if(::poll(&descriptor,1,5000)!=1 || !(descriptor.revents&POLLIN))return 17;
    unsigned received=0;
    for(;;){
        const auto count=::read(fd,bytes,sizeof(bytes));
        if(count<0 && errno==EINTR)continue;
        if(count<0 && errno==EAGAIN)break;
        if(count<=0)return 18;
        for(long at=0;at<count;){
            if(count-at<static_cast<long>(sizeof(inotify_event)))return 19;
            auto* event=reinterpret_cast<const inotify_event*>(bytes+at);
            at+=sizeof(*event)+event->len;
            if(at>count || event->wd!=wd || event->len<5 || std::strcmp(event->name,"item"))return 20;
            received|=event->mask;
        }
    }
    if(::close(fd) || received!=(IN_CREATE|IN_CLOSE_WRITE|IN_DELETE))return 21;
    return 0;
}
int launch(const char* file){
    const int supervisor=::getpid();
    char arg[]="started";
    char* args[]={const_cast<char*>(file),arg,nullptr};
    pid_t pid=::fork();
    if(pid<0)return 30;
    if(!pid){
        if(::setpgid(0,0))::_exit(31);
        if(::prctl(PR_SET_PDEATHSIG,SIGTERM))::_exit(32);
        if(::getppid()!=supervisor)::_exit(33);
        if(::signal(SIGINT,SIG_DFL)==SIG_ERR)::_exit(34);
        ::execv(file,args);::_exit(35);
    }
    int status=0;
    if(::waitpid(pid,&status,0)!=pid || !WIFEXITED(status))return 36;
    if(WEXITSTATUS(status)!=73)return WEXITSTATUS(status)+100;
    pid=::fork();
    if(pid<0)return 37;
    if(!pid){
        if(::prctl(PR_SET_PDEATHSIG,-1)!=-1 || errno!=EINVAL)::_exit(40);
        ::_exit(67);
    }
    if(::waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)!=67)return 38;
    return 0;
}
int main(int argc,char** argv){
    if(argc==2 && !std::strcmp(argv[1],"started"))return 73;
    if(argc!=1)return 10;
    if(int rc=watch())return rc;
    if(int rc=launch(argv[0]))return rc;
    return 42;
}
