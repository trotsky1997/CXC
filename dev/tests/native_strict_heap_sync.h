// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <vector>

namespace native {
namespace object {struct ObjectFile;}
namespace link {

// Absolute linked virtual addresses, from the selected objects' placed
// sections. The bucket and size addresses include the symbol's st_value.
// No application of this check to system-ABI or hosted compiler builds.
struct HeapSyncPlacements {
    uint64_t heap=0,sync=0,host=0,buckets=0,sizes=0;
};

struct HeapSyncCheck {
    const char* failure="not checked";
    uint32_t bodies=0,bytes=0,branches=0,direct_calls=0,local_syscalls=0;
    uint32_t lock_calls=0,unlock_calls=0,bucket_references=0;
    bool covered() const {return !failure;}
};

// G1 physical precondition only. The arguments must be the actual compiler
// allocator object and selected SDK sync.obj / host.obj. The linker owns
// selection, identity, and image validation. Does not certify a source
// program, pointer ownership, Linux scheduler fairness or page contents.
// Includes malloc, aligned_alloc and free. No calloc/realloc body evidence.
HeapSyncCheck check_native_heap_sync(const object::ObjectFile& heap,
    const object::ObjectFile& sync,const object::ObjectFile& host,
    const std::vector<uint8_t>& image,const HeapSyncPlacements& placed);
}
}
