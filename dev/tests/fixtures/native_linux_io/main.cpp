// SPDX-License-Identifier: Apache-2.0
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <thread>
#include <cstddef>

static_assert(sizeof(struct stat)==144 && alignof(struct stat)==8);
static_assert(__builtin_offsetof(struct stat,st_uid)==28);
static_assert(__builtin_offsetof(struct stat,st_gid)==32);
static_assert(__builtin_offsetof(struct stat,st_rdev)==40);
static_assert(__builtin_offsetof(struct stat,st_size)==48);
static_assert(__builtin_offsetof(struct stat,st_blksize)==56);
static_assert(__builtin_offsetof(struct stat,st_blocks)==64);
static_assert(__builtin_offsetof(struct stat,st_atim)==72);
static_assert(__builtin_offsetof(struct stat,st_mtim)==88);
static_assert(__builtin_offsetof(struct stat,st_ctim)==104);

int main(int argc,char** argv) {
    if(argc!=2 || ::chdir(argv[1]))return 1;
    errno=0;
    char cwd[4096]={};
    if(::getcwd(cwd,sizeof(cwd))!=cwd || cwd[0]!='/')return 2;
    if(::getcwd(cwd,1) || errno!=ERANGE)return 3;
    if(::getuid()!=::geteuid() || ::getgid()!=::getegid() || ::getpid()<=0 || ::getppid()<0)return 4;
    int dir=::open(".",O_RDONLY|O_CLOEXEC|O_DIRECTORY);
    if(dir<0 || ::fcntl(dir,F_GETFD)!=FD_CLOEXEC)return 5;
    struct stat s{};
    if(::fstat(dir,&s) || !S_ISDIR(s.st_mode))return 6;
    if(::fstatat(dir,"input",&s,AT_SYMLINK_NOFOLLOW) || !S_ISREG(s.st_mode) || s.st_size!=5 ||
       s.st_mtim.tv_sec!=1700000000L || s.st_mtim.tv_nsec!=123456789L ||
       s.st_uid!=::geteuid() || s.st_gid!=::getegid() || s.st_nlink!=2)return 7;
    const auto ino=s.st_ino, dev=s.st_dev;
    if(::fstatat(dir,"alias",&s,AT_SYMLINK_NOFOLLOW) || !S_ISLNK(s.st_mode) ||
       ::stat("alias",&s) || s.st_ino!=ino || s.st_dev!=dev ||
       ::lstat("alias",&s) || !S_ISLNK(s.st_mode))return 8;
    if(::openat(dir,"alias",O_RDONLY|O_NOFOLLOW)!=-1 || errno!=ELOOP)return 9;
    int fd=::openat(dir,"input",O_RDONLY|O_CLOEXEC|O_NONBLOCK|O_NOFOLLOW);
    if(fd<0 || ::fstat(fd,&s) || s.st_ino!=ino || !(::fcntl(fd,F_GETFL)&O_NONBLOCK))return 10;
    if(::isatty(fd)!=0 || errno!=ENOTTY)return 11;
    char data[8]={};
    if(::pread(fd,data,2,2)!=2 || data[0]!='C' || data[1]!='D' || ::lseek(fd,0,SEEK_CUR)!=0)return 12;
    if(::read(fd,data,8)!=5 || data[0]!='A' || data[4]!='E' || ::read(fd,data,8)!=0)return 13;
    if(::close(fd) || ::close(fd)!=-1 || errno!=EBADF)return 14;
    if(::readlink("alias",data,2)!=2 || data[0]!='i' || data[1]!='n' || data[2]!='C')return 15;
    if(::access("input",R_OK) || ::access("absent",F_OK)!=-1 || errno!=ENOENT)return 16;
    fd=::openat(dir,"out",O_CREAT|O_EXCL|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0 || ::fstat(fd,&s) || (s.st_mode&0777)!=0600)return 17;
    if(::open("out",O_RDWR|O_CREAT|O_EXCL,0600)!=-1 || errno!=EEXIST)return 18;
    int other=::open("out",O_RDWR|O_CREAT|O_NOFOLLOW,S_IRUSR|S_IWUSR);
    if(other<0 || ::flock(fd,LOCK_EX|LOCK_NB) || ::flock(other,LOCK_EX|LOCK_NB)!=-1 || errno!=EWOULDBLOCK)return 19;
    if(::flock(fd,LOCK_UN) || ::flock(other,LOCK_EX|LOCK_NB) || ::close(other))return 20;
    if(::write(fd,"a\0bc",4)!=4 || ::fsync(fd) || ::ftruncate(fd,3) || ::fchmod(fd,0700))return 21;
    int copy=::fcntl(fd,F_DUPFD_CLOEXEC,30);
    if(copy<30 || ::fcntl(copy,F_GETFD)!=FD_CLOEXEC || ::fcntl(copy,F_SETFD,0) || ::fcntl(copy,F_GETFD)!=0)return 22;
    if(::dup2(fd,copy)!=copy || ::lseek(copy,0,SEEK_SET)!=0 || ::read(fd,data,8)!=3 || data[1]!=0)return 23;
    if(::close(copy) || ::close(fd) || ::close(dir))return 24;
    int pipefd[2]={};
    if(::pipe2(pipefd,O_CLOEXEC|O_NONBLOCK) || ::read(pipefd[0],data,1)!=-1 || errno!=EAGAIN)return 25;
    int flags=::fcntl(pipefd[0],F_GETFL);
    if(::fcntl(pipefd[0],F_SETFL,flags&~O_NONBLOCK) || (::fcntl(pipefd[0],F_GETFL)&O_NONBLOCK))return 26;
    if(::write(pipefd[1],"x",1)!=1 || ::close(pipefd[1]) || ::read(pipefd[0],data,1)!=1 || data[0]!='x' ||
       ::read(pipefd[0],data,1)!=0 || ::close(pipefd[0]))return 27;
    int mem=::memfd_create("cx-stdin",MFD_CLOEXEC);
    if(mem<0 || ::fcntl(mem,F_GETFD)!=FD_CLOEXEC || ::write(mem,"cx",2)!=2 || ::lseek(mem,0,SEEK_SET)!=0 ||
       ::read(mem,data,2)!=2 || data[1]!='x' || ::close(mem))return 28;
    if(::unlink("alias") || ::unlink("alias")!=-1 || errno!=ENOENT)return 29;
    int child=0;
    errno=EDOM;
    std::thread t([&]{ if(::close(-1)==-1)child=errno; });
    t.join();
    if(child!=EBADF || errno!=EDOM)return 30;
    return 42;
}
