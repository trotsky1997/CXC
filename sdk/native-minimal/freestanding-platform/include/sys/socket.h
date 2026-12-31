// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_io.hpp>
#include <sys/uio.h>

// Linux x86-64 socket ABI. Protocol addresses and lengths pass unchanged
// between these definitions and the fixed operations in platform.obj.
using sa_family_t=unsigned short;
using socklen_t=unsigned;
struct sockaddr { sa_family_t sa_family; char sa_data[14]; };
struct sockaddr_storage {
    sa_family_t ss_family;
    unsigned char __padding[118];
    unsigned long __align;
};
struct msghdr {
    void* msg_name;
    socklen_t msg_namelen;
    iovec* msg_iov;
    size_t msg_iovlen;
    void* msg_control;
    size_t msg_controllen;
    int msg_flags;
};
struct ucred { pid_t pid; uid_t uid; gid_t gid; };
static_assert(sizeof(sockaddr)==16 && __builtin_offsetof(sockaddr,sa_data)==2);
static_assert(sizeof(sockaddr_storage)==128 && alignof(sockaddr_storage)==8);
static_assert(sizeof(msghdr)==56 && __builtin_offsetof(msghdr,msg_iov)==16 &&
              __builtin_offsetof(msghdr,msg_flags)==48 && sizeof(ucred)==12);

#define AF_UNSPEC 0
#define AF_UNIX 1
#define AF_INET 2
#define AF_INET6 10
#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#define SOCK_NONBLOCK 04000
#define SOCK_CLOEXEC 02000000
#define SOL_SOCKET 1
#define SO_REUSEADDR 2
#define SO_ERROR 4
#define SO_PEERCRED 17
#define SO_RCVTIMEO 20
#define SO_SNDTIMEO 21
#define MSG_TRUNC 0x20
#define MSG_DONTWAIT 0x40
#define MSG_NOSIGNAL 0x4000
#define SHUT_RD 0
#define SHUT_WR 1
#define SHUT_RDWR 2

inline int socket(int family,int type,int protocol) noexcept {
    return cx::native::linux_io::result(cx_linux_socket(family,type,protocol));
}
inline int socketpair(int family,int type,int protocol,int* sockets) noexcept {
    return cx::native::linux_io::result(cx_linux_socketpair(family,type,protocol,sockets));
}
inline int connect(int fd,const sockaddr* address,socklen_t length) noexcept {
    return cx::native::linux_io::result(cx_linux_connect(fd,address,length));
}
inline int bind(int fd,const sockaddr* address,socklen_t length) noexcept {
    return cx::native::linux_io::result(cx_linux_bind(fd,address,length));
}
inline int listen(int fd,int backlog) noexcept {
    return cx::native::linux_io::result(cx_linux_listen(fd,backlog));
}
inline int accept4(int fd,sockaddr* address,socklen_t* length,int flags) noexcept {
    return cx::native::linux_io::result(cx_linux_accept4(fd,address,length,flags));
}
inline int accept(int fd,sockaddr* address,socklen_t* length) noexcept {
    return ::accept4(fd,address,length,0);
}
inline int getsockname(int fd,sockaddr* address,socklen_t* length) noexcept {
    return cx::native::linux_io::result(cx_linux_getsockname(fd,address,length));
}
inline int getsockopt(int fd,int level,int option,void* data,socklen_t* length) noexcept {
    return cx::native::linux_io::result(cx_linux_getsockopt(fd,level,option,data,length));
}
inline int setsockopt(int fd,int level,int option,const void* data,socklen_t length) noexcept {
    return cx::native::linux_io::result(cx_linux_setsockopt(fd,level,option,data,length));
}
inline int shutdown(int fd,int how) noexcept {
    return cx::native::linux_io::result(cx_linux_shutdown(fd,how));
}
inline ssize_t sendto(int fd,const void* data,size_t size,int flags,const sockaddr* address,socklen_t length) noexcept {
    return cx::native::linux_io::result(cx_linux_sendto(fd,data,size,flags,address,length));
}
inline ssize_t recvfrom(int fd,void* data,size_t size,int flags,sockaddr* address,socklen_t* length) noexcept {
    return cx::native::linux_io::result(cx_linux_recvfrom(fd,data,size,flags,address,length));
}
inline ssize_t send(int fd,const void* data,size_t size,int flags) noexcept {
    return ::sendto(fd,data,size,flags,nullptr,0);
}
inline ssize_t recv(int fd,void* data,size_t size,int flags) noexcept {
    return ::recvfrom(fd,data,size,flags,nullptr,nullptr);
}
inline ssize_t recvmsg(int fd,msghdr* message,int flags) noexcept {
    return cx::native::linux_io::result(cx_linux_recvmsg(fd,message,flags));
}
