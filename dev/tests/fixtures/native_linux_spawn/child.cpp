// SPDX-License-Identifier: Apache-2.0
#include "child.hpp"
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <spawn.h>
#include <poll.h>

namespace {
int send_bytes(int fd,const char* data,std::size_t n){
    while(n){
        const auto written=::write(fd,data,n);
        if(written<0&&errno==EINTR)continue;
        if(written<=0)return 1;
        data+=written;
        n-=static_cast<std::size_t>(written);
    }
    return 0;
}

int child(const std::string& what){
    if(what=="echo"){
        const char* entry=std::getenv("CX_CHILD_PROBE");
        if(!entry || std::string(entry)!="local=entry" || ::access("marker",F_OK))return 1;
        char bytes[8]={};
        if(::read(0,bytes,sizeof(bytes))!=4 || bytes[0]!='P' || bytes[1] || bytes[3]!='Z')return 2;
        if(send_bytes(1,bytes,4) || send_bytes(2,"alert",5))return 3;
        return 17;
    }
    if(what=="both"){
        char out[4096];
        for(int i=0;i<4096;++i)out[i]=static_cast<char>(i);
        for(int i=0;i<64;++i)if(send_bytes(1,out,sizeof(out))||send_bytes(2,out,sizeof(out)))return 4;
        return 37;
    }
    if(what=="signal"){::kill(::getpid(),SIGKILL);return 5;}
    if(what=="path")return ::access("marker",F_OK)?6:83;
    if(what=="limit"){
        char block[8192]={};
        for(int i=0;i<2049;++i)if(send_bytes(1,block,sizeof(block)))return 7;
        if(send_bytes(2,"drained",7))return 8;
        return 0;
    }
    return 9;
}

int direct(const char* name){
    char path[]="next";
    char* argv[]={const_cast<char*>(name),const_cast<char*>("path"),nullptr};
    posix_spawn_file_actions_t actions{};
    if(posix_spawn_file_actions_init(&actions) || posix_spawn_file_actions_addchdir_np(&actions,path))return 20;
    path[0]='?';
    char env[]="PATH=/nonexistent:.";
    char* vars[]={env,nullptr};
    auto saved=environ;
    environ=vars;
    int pid=-1;
    int rc=::posix_spawnp(&pid,"owned-probe",&actions,nullptr,argv,vars);
    environ=saved;
    if(rc || pid<=0)return 21;
    int status=0;
    if(::waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)!=83)return 22;
    if(posix_spawn_file_actions_destroy(&actions))return 23;
    // A same-descriptor dup2 clears CLOEXEC. A separate close action must
    // leave the parent descriptor usable.
    // Loader and runner can reuse the lowest fds after a successful exec.
    const int dir=::open(".",O_RDONLY|O_DIRECTORY);
    if(dir<0)return 47;
    int fd=::fcntl(dir,F_DUPFD,58);
    if(fd<58 || ::close(dir))return 47;
    int retained=::fcntl(fd,F_DUPFD_CLOEXEC,32);
    if(retained<32 || posix_spawn_file_actions_init(&actions) ||
       posix_spawn_file_actions_adddup2(&actions,retained,retained) ||
       posix_spawn_file_actions_addclose(&actions,fd))return 48;
    std::string first=std::to_string(retained),second=std::to_string(fd);
    char* inspect[]={const_cast<char*>(name),first.data(),second.data(),nullptr};
    pid=-1;
    if(::posix_spawn(&pid,name,&actions,nullptr,inspect,vars) ||
       ::waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)!=84)return 49;
    if(posix_spawn_file_actions_destroy(&actions) || ::fcntl(retained,F_GETFD)!=FD_CLOEXEC ||
       ::close(retained))return 50;
    int vacant=::fcntl(fd,F_DUPFD_CLOEXEC,65);
    if(::close(fd))return 51;
    if(vacant<65 || ::close(vacant))return 24;
#if !__STDC_HOSTED__
    // Reuse the lowest vacant pair. An internal error-report pipe must
    // not accidentally supply a formerly closed descriptor to dup2.
    int empty[2];
    if(::pipe(empty) || ::close(empty[0]) || ::close(empty[1]))return 24;
    if(posix_spawn_file_actions_init(&actions) ||
       posix_spawn_file_actions_adddup2(&actions,empty[1],1))return 44;
    pid=-1;
    if(::posix_spawn(&pid,name,&actions,nullptr,argv,vars)!=EBADF || pid!=-1)return 45;
    if(posix_spawn_file_actions_destroy(&actions))return 46;
#endif
    if(posix_spawn_file_actions_init(&actions) ||
       posix_spawn_file_actions_adddup2(&actions,vacant,1))return 24;
    pid=-1;
    if(::posix_spawn(&pid,name,&actions,nullptr,argv,vars)!=EBADF || pid!=-1)return 25;
    if(posix_spawn_file_actions_destroy(&actions))return 26;
    if(::waitpid(-1,&status,WNOHANG)!=-1 || errno!=ECHILD)return 27;
    struct pollfd wait{vacant,POLLIN,0};
    if(::poll(&wait,1,0)!=1 || !(wait.revents&POLLNVAL))return 28;
    return 0;
}
}

int main(int argc,char** argv){
    if(argc==3) {
        if(::fcntl(std::atoi(argv[1]),F_GETFD)!=0)return 70;
        if(::fcntl(std::atoi(argv[2]),F_GETFD)!=-1 || errno!=EBADF)return 71;
        return 84;
    }
    if(argc==2)return child(argv[1]);
    if(argc!=1)return 90;
    if(int rc=direct(argv[0]))return rc;
    const cx::Path program(argv[0]);
    const cx::Path directory("next");
    const cx::child::Environment extra{{"CX_CHILD_PROBE","local=entry"}};
    if(std::getenv("CX_CHILD_PROBE"))return 91;
    const int input=::memfd_create("cx-input",MFD_CLOEXEC);
    if(input<0 || send_bytes(input,"P\0QZ",4) || ::lseek(input,0,SEEK_SET)!=0)return 30;
    auto r=cx::child::run(program,{"echo"},directory,true,input,&extra);
    if(::close(input) || r.status!=17 || r.out!=std::string("P\0QZ",4) || r.err!="alert")return 31;
    if(std::getenv("CX_CHILD_PROBE") || !::access("marker",F_OK))return 32;
    auto both=cx::child::run(program,{"both"},directory,true,-1,nullptr);
    if(both.status!=37 || both.out.size()!=262144 || both.out!=both.err)return 33;
    for(std::size_t n=0;n<both.out.size();++n)if(both.out[n]!=static_cast<char>(n))return 34;
    auto killed=cx::child::run(program,{"signal"},directory,true,-1,nullptr);
    if(killed.status!=128+SIGKILL)return 35;
    try { cx::child::run("missing",{},directory,true,-1,nullptr);return 36; }
    catch(const cx::internal::Failure& f){if(f.code!="spawn")return 37;}
    try { cx::child::run(program,{},"not-a-directory",true,-1,nullptr);return 38; }
    catch(const cx::internal::Failure& f){if(f.code!="spawn")return 39;}
    try { cx::child::run(program,{"limit"},directory,true,-1,nullptr);return 40; }
    catch(const cx::internal::Failure& f){if(f.code!="capture")return 41;}
    return 42;
}
