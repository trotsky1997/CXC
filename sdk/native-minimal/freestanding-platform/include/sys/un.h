// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <sys/socket.h>
struct sockaddr_un { sa_family_t sun_family; char sun_path[108]; };
static_assert(sizeof(sockaddr_un)==110 && __builtin_offsetof(sockaddr_un,sun_path)==2);
