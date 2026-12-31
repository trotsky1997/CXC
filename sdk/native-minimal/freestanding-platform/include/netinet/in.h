// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <sys/socket.h>
using in_port_t=unsigned short;
using in_addr_t=unsigned;
struct in_addr { in_addr_t s_addr; };
struct in6_addr { alignas(4) unsigned char s6_addr[16]; };
struct sockaddr_in {
    sa_family_t sin_family;
    in_port_t sin_port;
    in_addr sin_addr;
    unsigned char sin_zero[8];
};
struct sockaddr_in6 {
    sa_family_t sin6_family;
    in_port_t sin6_port;
    unsigned sin6_flowinfo;
    in6_addr sin6_addr;
    unsigned sin6_scope_id;
};
static_assert(sizeof(sockaddr_in)==16 && __builtin_offsetof(sockaddr_in,sin_addr)==4);
static_assert(sizeof(in6_addr)==16 && alignof(in6_addr)==4);
static_assert(sizeof(sockaddr_in6)==28 && __builtin_offsetof(sockaddr_in6,sin6_scope_id)==24);
#define INADDR_ANY 0U
#define INADDR_LOOPBACK 0x7f000001U
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
inline unsigned short htons(unsigned short n) noexcept {
    return static_cast<unsigned short>((n>>8)|(n<<8));
}
inline unsigned short ntohs(unsigned short n) noexcept { return htons(n); }
inline unsigned htonl(unsigned n) noexcept {
    return (n>>24)|((n>>8)&0xff00U)|((n<<8)&0xff0000U)|(n<<24);
}
inline unsigned ntohl(unsigned n) noexcept { return htonl(n); }
