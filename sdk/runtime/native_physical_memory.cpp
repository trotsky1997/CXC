// SPDX-License-Identifier: Apache-2.0
#include "include/cx/native_physical_memory.hpp"
#include "native_physical_memory_detail.hpp"
#include "kernel.hpp"

namespace {
// Linux x86-64 LP64 sysinfo UAPI (not a public libc structure).
// The kernel writes the complete fixed extent, including unused fields.
// ABI references: Linux include/uapi/linux/sysinfo.h and x86 syscall table.
struct alignas(8) SysinfoPacket {
    long uptime;
    unsigned long loads[3];
    unsigned long totalram,freeram,sharedram,bufferram;
    unsigned long totalswap,freeswap;
    unsigned short procs,pad;
    unsigned int alignment_pad;
    unsigned long totalhigh,freehigh;
    unsigned int mem_unit,tail_pad;
};
static_assert(sizeof(long)==8 && sizeof(unsigned int)==4 &&
    sizeof(unsigned short)==2 && sizeof(SysinfoPacket)==112 &&
    alignof(SysinfoPacket)==8 &&
    __builtin_offsetof(SysinfoPacket,totalram)==32 &&
    __builtin_offsetof(SysinfoPacket,procs)==80 &&
    __builtin_offsetof(SysinfoPacket,pad)==82 &&
    __builtin_offsetof(SysinfoPacket,totalhigh)==88 &&
    __builtin_offsetof(SysinfoPacket,freehigh)==96 &&
    __builtin_offsetof(SysinfoPacket,mem_unit)==104);
}
extern "C" unsigned long long cxcrt_physical_memory_bytes() noexcept {
    SysinfoPacket info{};
    // Linux x86-64 sysinfo(99), one synchronous read-only kernel query
    // into owned aligned stack storage. Never interpret a failed packet.
    if(kernel(99,reinterpret_cast<long>(&info))!=0)
        return 0;
    return cx::native::detail::checked_physical_memory_bytes(info.totalram,info.mem_unit);
}
