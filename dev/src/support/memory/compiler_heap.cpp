// SPDX-License-Identifier: Apache-2.0
// Small allocations in a freestanding compiler include symbol names, section
// contents and relocations. Give these objects slots in shared pages. The
// hosted tools and Linux applications using the system ABI retain their own
// C allocator. No allocation policy of the programs being compiled changes.
#if defined(__linux__) && defined(__x86_64__) && !__STDC_HOSTED__ && !defined(__CX_NATIVE_SYSTEM_ABI__)

#include <new>

using Size = __SIZE_TYPE__;
extern "C" void* cxcrt_allocate(Size, Size) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
extern "C" void cxcrt_wait32(const unsigned*, unsigned) noexcept;
extern "C" void cxcrt_wake32(const unsigned*, bool) noexcept;

namespace {
constexpr Size alignment = 16;
// Leave room for the platform record and alignment adjustment inside
// sixteen 4 KiB Linux pages. Correctness does not depend on page size.
constexpr Size page_bytes = 64 * 1024 - 64;
constexpr Size direct = Size(1) << 63;
// Even five-level x86-64 paging cannot represent a Linux user allocation
// spanning 2^56 bytes. Reject impossible extents before making a syscall.
constexpr Size max_bytes = (Size(1) << 56) - 1;
constexpr Size sizes[] = {16, 32, 48, 64, 96, 128, 192, 256, 384, 512, 768, 1024, 1536, 2048, 3072, 4096};
constexpr Size count = sizeof(sizes) / sizeof(sizes[0]);

struct Record {
    void* owner;
    Size length;
};
static_assert(sizeof(Record) == alignment && __BIGGEST_ALIGNMENT__ <= alignment);

struct Page {
    Page* next;
    Page* prev;
    void* recycled;
    Size index;
    Size used;
    Size live;
};

struct Bucket {
    unsigned state;
    Page* available;
    Page* spare;
};
Bucket buckets[count];

// 0 = unlocked, 1 = locked, 2 = locked with possible waiters. No calls to
// the allocating runtime in the lock protocol, including on contention.
void lock(Bucket& b) noexcept
{
    unsigned expected = 0;
    if (!__atomic_compare_exchange_n(&b.state, &expected, 1u, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
        while (__atomic_exchange_n(&b.state, 2u, __ATOMIC_ACQUIRE))
            cxcrt_wait32(&b.state, 2);
}

void unlock(Bucket& b) noexcept
{
    if (__atomic_exchange_n(&b.state, 0u, __ATOMIC_RELEASE) == 2)
        cxcrt_wake32(&b.state, false);
}

void attach(Bucket& b, Page* p) noexcept
{
    p->prev = nullptr;
    p->next = b.available;
    if (p->next)
        p->next->prev = p;
    b.available = p;
}

void detach(Bucket& b, Page* p) noexcept
{
    if (p->prev)
        p->prev->next = p->next;
    else
        b.available = p->next;
    if (p->next)
        p->next->prev = p->prev;
}

Size capacity(Size stride) noexcept
{
    return (page_bytes - sizeof(Page)) / stride;
}

void* acquire(Size index, Size n) noexcept
{
    static_assert(sizeof(Page) % alignment == 0);
    const Size stride = sizeof(Record) + sizes[index];
    Bucket& b = buckets[index];
    lock(b);
    Page* p = b.available;
    if (!p) {
        p = b.spare;
        b.spare = nullptr;
        if (!p) {
            void* raw = cxcrt_allocate(page_bytes, alignment);
            if (!raw) {
                unlock(b);
                return nullptr;
            }
            p = ::new (raw) Page{nullptr, nullptr, nullptr, index, 0, 0};
        }
        attach(b, p);
    }
    void* slot = p->recycled;
    if (slot)
        __builtin_memcpy(&p->recycled, slot, sizeof(void*));
    else {
        slot = reinterpret_cast<unsigned char*>(p) + sizeof(Page) + p->used * stride;
        ++p->used;
    }
    if (++p->live == capacity(stride))
        detach(b, p);
    unlock(b);
    const Record record{p, n};
    __builtin_memcpy(slot, &record, sizeof(record));
    return static_cast<unsigned char*>(slot) + sizeof(Record);
}

void recycle(Page* p, void* slot) noexcept
{
    // The constant class id is valid while this caller owns a live slot.
    const Size index = p->index;
    Bucket& b = buckets[index];
    lock(b);
    if (p->live == capacity(sizeof(Record) + sizes[index]))
        attach(b, p);
    __builtin_memcpy(slot, &p->recycled, sizeof(void*));
    p->recycled = slot;
    Page* retired = nullptr;
    if (!--p->live) {
        detach(b, p);
        retired = b.spare;
        b.spare = p;
    }
    unlock(b);
    // Retain at most one unused page per size class.
    if (retired)
        cxcrt_deallocate(retired);
}

Record read_record(void* ptr) noexcept
{
    Record record;
    __builtin_memcpy(&record, static_cast<unsigned char*>(ptr) - sizeof(Record), sizeof(record));
    return record;
}

void* allocate(Size n, Size align) noexcept
{
    if (align <= alignment) {
        for (Size i = 0; i < count; ++i)
            if (sizes[i] >= n)
                return acquire(i, n);
        align = alignment;
    }
    if (align > max_bytes / 2 || n > max_bytes - 2 * align ||
        max_bytes - 2 * align - n < 64)
        return nullptr;
    void* base = cxcrt_allocate((n ? n : 1) + align, align);
    if (!base)
        return nullptr;
    auto* data = static_cast<unsigned char*>(base) + align;
    const Record record{base, n | direct};
    __builtin_memcpy(data - sizeof(Record), &record, sizeof(record));
    return data;
}
} // namespace

extern "C" void* malloc(Size n) noexcept
{
    return allocate(n, alignment);
}

extern "C" void free(void* ptr) noexcept
{
    if (ptr) {
        const Record record = read_record(ptr);
        if (record.length & direct)
            cxcrt_deallocate(record.owner);
        else
            recycle(static_cast<Page*>(record.owner), static_cast<unsigned char*>(ptr) - sizeof(Record));
    }
}

extern "C" void* aligned_alloc(Size align, Size n) noexcept
{
    if (!align || (align & (align - 1)) || n % align)
        return nullptr;
    return allocate(n, align);
}

extern "C" void* calloc(Size count_in, Size size) noexcept
{
    Size n;
    if (__builtin_mul_overflow(count_in, size, &n))
        return nullptr;
    void* ptr = malloc(n);
    if (ptr && n)
        __builtin_memset(ptr, 0, n);
    return ptr;
}

extern "C" void* realloc(void* old, Size n) noexcept
{
    if (!old)
        return malloc(n);
    if (!n) {
        free(old);
        return nullptr;
    }
    const Size length = read_record(old).length & ~direct;
    if (n == length)
        return old;
    void* ptr = malloc(n);
    if (ptr) {
        __builtin_memcpy(ptr, old, n < length ? n : length);
        free(old);
    }
    return ptr;
}
#endif
