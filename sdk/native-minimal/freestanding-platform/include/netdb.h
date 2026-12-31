// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <netinet/in.h>

// External Linux LP64 libc contract. A selected-only link intentionally has
// no resolver. A successful lookup must be released by that same library.
struct addrinfo {
    int ai_flags;
    int ai_family;
    int ai_socktype;
    int ai_protocol;
    socklen_t ai_addrlen;
    sockaddr* ai_addr;
    char* ai_canonname;
    addrinfo* ai_next;
};
static_assert(sizeof(addrinfo)==48 && __builtin_offsetof(addrinfo,ai_addr)==24 &&
              __builtin_offsetof(addrinfo,ai_next)==40);
#define AI_NUMERICHOST 4
#define AI_NUMERICSERV 0x400
#define EAI_NONAME (-2)
#define EAI_SYSTEM (-11)
extern "C" int getaddrinfo(const char*,const char*,const addrinfo*,addrinfo**);
extern "C" void freeaddrinfo(addrinfo*) noexcept;
