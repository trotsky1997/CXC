// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_linux_io.hpp>
// Anonymous input files for CX run_input.
#define MFD_CLOEXEC 1u
extern "C" inline int memfd_create(const char* label,unsigned flags) noexcept {
    return cx::native::linux_io::result(cx_linux_memfd_create(label,flags));
}
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_FAILED ((void*)-1L)
#define MS_SYNC 4
extern "C" {
inline void* mmap(void* addr,size_t size,int prot,int flags,int fd,off_t offset) noexcept {
    if(addr){errno=EINVAL;return MAP_FAILED;}
    return reinterpret_cast<void*>(cx::native::linux_io::result(cx_linux_map_file(size,prot,flags,fd,offset)));
}
inline int munmap(void* addr,size_t size) noexcept {
    return cx::native::linux_io::result(cx_linux_unmap_file(addr,size));
}
inline int msync(void* addr,size_t size,int flags) noexcept {
    if(flags!=MS_SYNC){errno=EINVAL;return -1;}
    return cx::native::linux_io::result(cx_linux_sync_file(addr,size));
}
}

#if defined(__CX_NATIVE_SYSTEM_ABI__)
#include <cx/native_linux_system.hpp>
extern "C" int cx_system_shm_open(const char*,int,mode_t) asm("shm_open");
extern "C" int cx_system_shm_unlink(const char*) asm("shm_unlink");
inline int shm_open(const char* name,int flags,mode_t mode) {
    return cx::native::linux_system::result(cx_system_shm_open(name,flags,mode));
}
inline int shm_unlink(const char* name) {
    return cx::native::linux_system::result(cx_system_shm_unlink(name));
}
#endif
