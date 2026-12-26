// SPDX-License-Identifier: Apache-2.0
// Actual Native-generated Host ABI ET_REL TLS partner, no host compiler/linker.
extern "C" {
extern constinit thread_local int native_init;
extern constinit thread_local int native_zero;
constinit thread_local int host_init=7;
constinit thread_local int host_zero;
int* host_native_address() noexcept{return &native_init;}
int* host_local_address() noexcept{return &host_init;}
int host_step() noexcept{
    native_init+=5;native_zero+=11;host_init+=2;host_zero+=5;
    return native_init+native_zero+host_init+host_zero;
}
}
