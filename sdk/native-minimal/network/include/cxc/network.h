// SPDX-License-Identifier: Apache-2.0
#pragma once
// Ordinary Native task-local loopback ABI. No arbitrary destination API.
extern "C" int cx_net_listen(unsigned* port) noexcept;
extern "C" int cx_net_connect(int listener,unsigned timeout_ms) noexcept;
extern "C" int cx_net_accept(int listener,unsigned timeout_ms) noexcept;
// events: 1 readable, 2 writable; timeout ready=0; cancellation -125
// before waiting. Cancellation is explicit pre-wait, not asynchronous.
extern "C" int cx_net_wait(int socket,unsigned events,unsigned timeout_ms,bool canceled,unsigned* ready) noexcept;
extern "C" int cx_net_send(int,const unsigned char*,unsigned) noexcept;
extern "C" int cx_net_recv(int,unsigned char*,unsigned) noexcept;
extern "C" int cx_net_shutdown_write(int) noexcept;
extern "C" int cx_net_close(int) noexcept;
