// SPDX-License-Identifier: Apache-2.0
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/time.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

int main() {
    const unsigned long layout[]={
        sizeof(sockaddr),alignof(sockaddr),sizeof(sockaddr_storage),alignof(sockaddr_storage),
        sizeof(sockaddr_in),__builtin_offsetof(sockaddr_in,sin_addr),
        sizeof(sockaddr_in6),__builtin_offsetof(sockaddr_in6,sin6_addr),
        __builtin_offsetof(sockaddr_in6,sin6_scope_id),alignof(in6_addr),
        sizeof(sockaddr_un),__builtin_offsetof(sockaddr_un,sun_path),sizeof(ucred),sizeof(iovec),
        sizeof(msghdr),__builtin_offsetof(msghdr,msg_iov),__builtin_offsetof(msghdr,msg_control),
        __builtin_offsetof(msghdr,msg_flags),sizeof(addrinfo),__builtin_offsetof(addrinfo,ai_addr),
        __builtin_offsetof(addrinfo,ai_canonname),__builtin_offsetof(addrinfo,ai_next),
        sizeof(timeval),sizeof(socklen_t),sizeof(sa_family_t),sizeof(in_port_t),
        htons(0x80ff),ntohs(0x8001),htonl(INADDR_LOOPBACK),ntohl(0x8041ff00U),
        EPROTO,ENOTSOCK,EADDRINUSE,ECONNABORTED,ETIMEDOUT,EINPROGRESS
    };
    if(write(1,layout,sizeof(layout))!=sizeof(layout)) return 1;
    int pair[2]={-1,-1};
    errno=EINTR;
    if(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,pair)!=0 || errno!=EINTR) return 2;
    if(fcntl(pair[0],F_GETFD)!=FD_CLOEXEC || fcntl(pair[1],F_GETFD)!=FD_CLOEXEC) return 3;
    ucred peer{};
    socklen_t length=sizeof(peer);
    if(getsockopt(pair[0],SOL_SOCKET,SO_PEERCRED,&peer,&length) || length!=sizeof(peer) ||
       peer.pid!=getpid() || peer.uid!=geteuid() || peer.gid!=getegid()) return 4;
    char buffer[4]{};
    if(recv(pair[1],buffer,4,MSG_DONTWAIT)!=-1 || errno!=EAGAIN) return 5;
    if(send(pair[0],"a\0b",3,MSG_NOSIGNAL)!=3 || recv(pair[1],buffer,4,0)!=3 ||
       std::memcmp(buffer,"a\0b",3)!=0) return 6;
    if(shutdown(pair[0],SHUT_WR)!=0 || recv(pair[1],buffer,4,0)!=0 ||
       send(pair[0],"x",1,MSG_NOSIGNAL)!=-1 || errno!=EPIPE) return 7;
    if(close(pair[0]) || close(pair[1])) return 8;
    if(recv(pair[0],buffer,4,0)!=-1 || errno!=EBADF) return 9;
    int pipes[2]{};
    if(pipe(pipes)!=0) return 10;
    if(send(pipes[0],"!",1,MSG_NOSIGNAL)!=-1 || errno!=ENOTSOCK) return 11;
    if(close(pipes[0]) || close(pipes[1])) return 12;
    int datagram=socket(AF_INET,SOCK_DGRAM|SOCK_NONBLOCK,IPPROTO_UDP);
    if(datagram<0 || !(fcntl(datagram,F_GETFL)&O_NONBLOCK)) return 13;
    sockaddr_in local{};
    local.sin_family=AF_INET;
    local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    auto address=reinterpret_cast<sockaddr*>(&local);
    length=sizeof(local);
    if(bind(datagram,address,length) || getsockname(datagram,address,&length) ||
       length!=sizeof(local) || !ntohs(local.sin_port)) return 14;
    int other=socket(AF_INET,SOCK_DGRAM,0);
    if(other<0 || bind(other,address,length)!=-1 || errno!=EADDRINUSE) return 15;
    if(sendto(other,"abcde",5,0,address,length)!=5) return 16;
    iovec parts[]={{buffer,1},{buffer+1,3}};
    msghdr message{};
    message.msg_iov=parts;message.msg_iovlen=2;
    if(recvmsg(datagram,&message,MSG_TRUNC)!=5 || !(message.msg_flags&MSG_TRUNC) ||
       std::memcmp(buffer,"abcd",4)!=0) return 17;
    if(sendto(other,"",0,0,address,length)!=0 ||
       recvfrom(datagram,buffer,4,0,address,&length)!=0 || !ntohs(local.sin_port)) return 18;
    if(setsockopt(other,SOL_SOCKET,-1,&other,sizeof(other))!=-1 || errno!=ENOPROTOOPT) return 19;
    if(close(datagram) || close(other)) return 20;
    if(socket(-1,SOCK_STREAM,0)!=-1 || errno!=EAFNOSUPPORT) return 21;
    if(std::strcmp(std::strerror(ECONNREFUSED),"Connection refused")!=0) return 22;
    return 42;
}
