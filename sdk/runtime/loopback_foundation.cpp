// SPDX-License-Identifier: Apache-2.0
// Ordinary Linux-x64 synchronous bounded loopback foundation. No arbitrary
// hostname, address, port selection, external connection, or socket creation
// API; connect derives only the pinned caller-owned listening endpoint.
#include "kernel.hpp"
#include "../native-minimal/network/include/cxc/network.h"
namespace {
constexpr int invalid=-22, canceled_status=-125, timeout_status=-110;
constexpr int af_inet=2, sock_stream=1, local_flags=02000000|04000;
constexpr unsigned localhost=0x0100007f; // Linux x64 little endian, 127.0.0.1
struct Address {unsigned short family,port;unsigned ip;unsigned char zero[8];};
struct PollFd {int fd;short events,revents;};
struct TimeSpec {long sec,nsec;};
// Exact Linux x64 fstat record layout (same native ABI as system runtime).
struct KernelStat {unsigned long dev,ino,links;unsigned mode,uid,gid,pad;
    unsigned long special;long size,block_size,blocks;
    unsigned long at,an,mt,mn,ct,cn;long reserved[3];};
static_assert(sizeof(KernelStat)==144);
struct ConnectionIdentity {unsigned long dev,ino;int fd;bool active;};
// Ordinary single-thread owner scope. Only a successfully peer-verified
// connect/accept can mint a record. No arbitrary descriptor adoption.
constexpr unsigned connection_limit=64;
ConnectionIdentity connections[connection_limit];
int socket_identity(int fd,KernelStat* st) noexcept {
    long r=kernel(5,fd,reinterpret_cast<long>(st));
    return r<0?int(r):(st->mode&0170000)==0140000?0:invalid;
}
int remember_connection(int fd) noexcept {
    KernelStat st;int r=socket_identity(fd,&st);if(r<0)return r;
    unsigned vacant=connection_limit;
    for(unsigned i=0;i<connection_limit;++i) {
        auto& e=connections[i];
        if(e.active&&e.fd==fd) {
            // A reused descriptor must not inherit an old identity.
            e.active=false;
        }
        if(!e.active&&vacant==connection_limit)vacant=i;
    }
    if(vacant==connection_limit)return -24;
    auto& e=connections[vacant];e.dev=st.dev;e.ino=st.ino;e.fd=fd;e.active=true;
    return 0;
}
bool owns_connection(int fd) noexcept {
    KernelStat st;int r=socket_identity(fd,&st);if(r<0)return false;
    for(unsigned i=0;i<connection_limit;++i) {
        const auto& e=connections[i];
        if(e.active&&e.fd==fd&&e.dev==st.dev&&e.ino==st.ino)return true;
    }
    return false;
}
void forget_connection(int fd) noexcept {
    for(unsigned i=0;i<connection_limit;++i)
        if(connections[i].active&&connections[i].fd==fd)connections[i].active=false;
}

static_assert(sizeof(Address)==16 && sizeof(PollFd)==8 && sizeof(TimeSpec)==16);
long close_raw(int fd) noexcept {return kernel(3,fd);}
int socket_type(int fd,int option,int* value) noexcept {
    unsigned size=sizeof(int);
    long r=kernel(55,fd,1,option,reinterpret_cast<long>(value),reinterpret_cast<long>(&size));
    return r<0?int(r):size==sizeof(int)?0:invalid;
}
bool address_ok(const Address& a,unsigned size) noexcept {
    return size==sizeof(Address)&&a.family==af_inet&&a.ip==localhost&&a.port!=0;
}
int address_of(int fd,Address* a,bool peer=false) noexcept {
    if(fd<0)return invalid;
    unsigned size=sizeof(Address);
    long r=kernel(peer?52:51,fd,reinterpret_cast<long>(a),reinterpret_cast<long>(&size));
    return r<0?int(r):address_ok(*a,size)?0:invalid;
}
int local_socket(int fd,Address* a,bool listener=false) noexcept {
    int r=address_of(fd,a);if(r<0)return r;
    int type=0;r=socket_type(fd,3,&type);if(r<0)return r;
    if(type!=sock_stream)return invalid;
    if(listener) {
        int listening=0;r=socket_type(fd,30,&listening);
        if(r<0)return r;if(listening!=1)return invalid;
    }
    return 0;
}
int connected(int fd) noexcept {
    Address a;int r=local_socket(fd,&a);if(r<0)return r;
    return address_of(fd,&a,true);
}
long now_ms() noexcept {
    TimeSpec t;long r=kernel(228,1,reinterpret_cast<long>(&t));
    return r<0?r:t.sec*1000+t.nsec/1000000;
}
// Poll to a fixed monotonic deadline across EINTR. 0 means actual timeout,
// ready bits reflect actual poll events; HUP is readable EOF, not writable.
int poll_until(int fd,unsigned events,long deadline,unsigned* ready,bool connect=false) noexcept {
    *ready=0;
    for(;;) {
        long current=now_ms();if(current<0)return int(current);
        long left=deadline>current?deadline-current:0;
        PollFd p;p.fd=fd;p.events=short((events&1?1:0)|(events&2?4:0));p.revents=0;
        long r=kernel(7,reinterpret_cast<long>(&p),1,left);
        if(r==-4){if(left==0)return 0;continue;}
        if(r<=0)return int(r);
        if(p.revents&0x20)return -9;
        if((p.revents&8)&&!connect) {
            int error=0;int e=socket_type(fd,4,&error);if(e<0)return e;
            return error?-error:-5;
        }
        if(connect&&(p.revents&(4|8|16))){*ready=2;return 0;}
        if((events&1)&&(p.revents&(1|16)))*ready|=1;
        if((events&2)&&(p.revents&4)&&!(p.revents&16))*ready|=2;
        if(!*ready&&(p.revents&16))return -32;
        return 0;
    }
}
}
extern "C" int cx_net_listen(unsigned* port) noexcept {
    if(!port)return invalid;
    *port=0;
    const long fd=kernel(41,af_inet,sock_stream|local_flags,0);if(fd<0)return int(fd);
    Address address;address.family=af_inet;address.port=0;address.ip=localhost;
    for(unsigned i=0;i<8;++i)address.zero[i]=0;
    long r=kernel(49,fd,reinterpret_cast<long>(&address),sizeof(Address));
    if(r<0){close_raw(int(fd));return int(r);}
    r=kernel(50,fd,4);if(r<0){close_raw(int(fd));return int(r);}
    r=local_socket(int(fd),&address,true);
    if(r<0){close_raw(int(fd));return int(r);}
    *port=(unsigned(address.port&255)<<8)|(unsigned(address.port)>>8);
    return int(fd);
}
extern "C" int cx_net_connect(int listener,unsigned timeout_ms) noexcept {
    if(timeout_ms>2000)return invalid;
    Address endpoint;
    int r=local_socket(listener,&endpoint,true);if(r<0)return r;
    const long start=now_ms();if(start<0)return int(start);
    long fd=kernel(41,af_inet,sock_stream|local_flags,0);if(fd<0)return int(fd);
    long c=kernel(42,fd,reinterpret_cast<long>(&endpoint),sizeof(Address));
    if(c==-115||c==-4) {
        unsigned ready=0;
        r=poll_until(int(fd),2,start+timeout_ms,&ready,true);
        if(r<0||!ready){close_raw(int(fd));return r<0?r:timeout_status;}
        int error=0;r=socket_type(int(fd),4,&error);
        if(r<0||error){close_raw(int(fd));return r<0?r:-error;}
    } else if(c<0) {close_raw(int(fd));return int(c);}
    r=connected(int(fd));
    if(r>=0)r=remember_connection(int(fd));
    if(r<0){close_raw(int(fd));return r;}
    return int(fd);
}
extern "C" int cx_net_accept(int listener,unsigned timeout_ms) noexcept {
    if(timeout_ms>2000)return invalid;
    Address local;int r=local_socket(listener,&local,true);if(r<0)return r;
    const long start=now_ms();if(start<0)return int(start);
    const long deadline=start+timeout_ms;
    for(;;) {
        Address peer;unsigned size=sizeof(peer);
        long fd=kernel(288,listener,reinterpret_cast<long>(&peer),reinterpret_cast<long>(&size),local_flags);
        if(fd>=0) {
            if(!address_ok(peer,size)||connected(int(fd))<0){close_raw(int(fd));return invalid;}
            r=remember_connection(int(fd));
            if(r<0){close_raw(int(fd));return r;}
            return int(fd);
        }
        if(fd!=-11&&fd!=-4)return int(fd);
        unsigned ready=0;r=poll_until(listener,1,deadline,&ready);
        if(r<0||!ready)return r<0?r:timeout_status;
        // After a readiness race, stop on the original deadline.
        long now=now_ms();if(now<0)return int(now);if(now>=deadline)return timeout_status;
    }
}
extern "C" int cx_net_wait(int fd,unsigned events,unsigned timeout_ms,bool canceled,unsigned* ready) noexcept {
    if(!ready)return invalid;*ready=0;
    if(!events||events>3||timeout_ms>2000)return invalid;
    if(canceled)return canceled_status;
    Address a;int r=local_socket(fd,&a);if(r<0)return r;
    long start=now_ms();if(start<0)return int(start);
    return poll_until(fd,events,start+timeout_ms,ready);
}
extern "C" int cx_net_send(int fd,const unsigned char* buffer,unsigned size) noexcept {
    if(size>64||(!buffer&&size))return invalid;
    int r=connected(fd);if(r<0)return r;
    return int(kernel(44,fd,reinterpret_cast<long>(buffer),size,0x4000,0,0)); // MSG_NOSIGNAL
}
extern "C" int cx_net_recv(int fd,unsigned char* buffer,unsigned size) noexcept {
    if(size>64||(!buffer&&size))return invalid;
    const int r=connected(fd);
    if(r>=0)return int(kernel(45,fd,reinterpret_cast<long>(buffer),size,0,0,0));
    // After orderly bilateral shutdown Linux can forget the peer
    // endpoint, while the actual same socket remains locally addressable.
    // Narrow exception ONLY for a previously minted peer-verified
    // connection with matching live inode and genuine terminal HUP.
    if(r!=-107||!owns_connection(fd))return r;
    Address local;if(local_socket(fd,&local)<0)return r;
    PollFd p;p.fd=fd;p.events=1;p.revents=0;
    long observed=kernel(7,reinterpret_cast<long>(&p),1,0);
    if(observed<0)return int(observed);
    if(observed!=1||!(p.revents&16)||(p.revents&(8|32)))return r;
    // The exact previously peer-verified socket can retain genuine
    // queued bytes even after bilateral shutdown forgets the peer name.
    // Receive at most the caller's proved capacity into a fixed scratch
    // buffer, validate the actual result, then transfer only those bytes.
    // HUP alone does not imply EOF; only a positive-capacity kernel zero
    // receive does. No changed caller bytes on an actual error.
    unsigned char scratch[64];
    observed=kernel(45,fd,reinterpret_cast<long>(scratch),size,0x40,0,0); // MSG_DONTWAIT
    if(observed<0)return int(observed);
    if(static_cast<unsigned long>(observed)>size)return -5;
    for(unsigned i=0;i<static_cast<unsigned>(observed);++i)buffer[i]=scratch[i];
    return int(observed);
}
extern "C" int cx_net_shutdown_write(int fd) noexcept {
    int r=connected(fd);if(r<0)return r;
    return int(kernel(48,fd,1));
}
extern "C" int cx_net_close(int fd) noexcept {
    Address a;int r=local_socket(fd,&a);if(r<0)return r;
    forget_connection(fd);
    return int(close_raw(fd));
}
