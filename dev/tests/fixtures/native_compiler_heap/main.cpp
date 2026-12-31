// SPDX-License-Identifier: Apache-2.0
// Linux LP64. Use the same test object with the compiler heap and the SDK
// allocator. The independent hosted C++17 comparison omits the private
// refusal rules. Argument "p" requests an enforced ENOMEM test. Argument
// "h" checks the private provider's Linux x86-64 virtual address limit.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <thread>

namespace {
using Byte = unsigned char;
using Size = std::size_t;

bool aligned(const void* p, Size alignment) {
    return p && (reinterpret_cast<std::uintptr_t>(p) % alignment) == 0;
}

void fill(Byte* p, Size n, unsigned seed) {
    for (Size i = 0; i < n; ++i)
        p[i] = static_cast<Byte>(seed + 17 * i);
}

bool preserved(const Byte* p, Size n, unsigned seed) {
    for (Size i = 0; i < n; ++i)
        if (p[i] != static_cast<Byte>(seed + 17 * i)) return false;
    return true;
}

bool zero(const Byte* p, Size n) {
    for (Size i = 0; i < n; ++i)
        if (p[i]) return false;
    return true;
}

int virtual_limit() {
    // Below PTRDIFF_MAX, above even the five-level x86-64 user address space.
    volatile Size impossible = Size(1) << 61;
    if (std::malloc(impossible) || std::aligned_alloc(4096, impossible)) return 27;
    if (std::calloc(impossible / 16, 16)) return 28;
    auto* p = static_cast<Byte*>(std::malloc(23));
    if (!p) return 29;
    fill(p, 23, 42);
    if (std::realloc(p, impossible) || !preserved(p, 23, 42)) return 30;
    std::free(p);
    return 42;
}

int boundaries(bool pressure) {
    std::free(nullptr);
    std::free(std::malloc(0));
    std::free(std::calloc(0, 31));
    std::free(std::calloc(31, 0));

    // Runtime values also exercise the provider in an optimizing hosted build.
    volatile Size impossible = static_cast<Size>(PTRDIFF_MAX) + 1;
    volatile Size wrapping = SIZE_MAX / 2 + 2;
    if (std::malloc(impossible)) return 1;
    if (std::calloc(wrapping, 2) || std::calloc(2, wrapping)) return 2;
    if (std::aligned_alloc(4096, impossible)) return 3;
    if (std::realloc(nullptr, impossible)) return 4;

    // Test both a small block and a separate mapping. Failure must leave
    // the original allocation readable, writable and independently freeable.
    for (int pass = 0; pass != 2; ++pass) {
        const Size n = pass ? 131101 : 37;
        auto* p = static_cast<Byte*>(std::realloc(nullptr, n));
        if (!aligned(p, alignof(std::max_align_t))) return 5;
        fill(p, n, 37);
        auto* other = static_cast<Byte*>(std::malloc(37));
        if (!other) return 6;
        fill(other, 37, 41);
        if (std::realloc(p, impossible)) return 7;
        if (!preserved(p, n, 37) || !preserved(other, 37, 41)) return 8;
        if (pressure) {
            // The runner must impose a data limit. This ordinary request
            // should reach mmap and fail beyond the arithmetic checks.
            volatile Size no_space = Size(1) << 28;
            if (std::realloc(p, no_space)) return 24;
            if (!preserved(p, n, 37) || !preserved(other, 37, 41)) return 25;
        }
        fill(p, n, 53);
        auto* grown = static_cast<Byte*>(std::realloc(p, n + 196613));
        if (!aligned(grown, alignof(std::max_align_t)) || !preserved(grown, n, 53)) return 9;
        fill(grown, n + 196613, 61);
        auto* shrunk = static_cast<Byte*>(std::realloc(grown, 17));
        if (!aligned(shrunk, alignof(std::max_align_t)) || !preserved(shrunk, 17, 61)) return 10;
        std::free(shrunk);
        if (!preserved(other, 37, 41)) return 11;
        std::free(other);
    }
    for (Size a = alignof(std::max_align_t); a <= 65536; a *= 2) {
        const Size n = 3 * a;
        auto* p = static_cast<Byte*>(std::aligned_alloc(a, n));
        if (!aligned(p, a)) return 12;
        fill(p, n, 29);
        if (!preserved(p, n, 29)) return 13;
        std::free(p);
    }
#ifdef CX_TEST_STANDALONE_HEAP
    // Refusal is specific to both standalone providers. Hosted aligned_alloc
    // versions differ on these invalid arguments.
    volatile Size bad_align = 24, bad_size = 31;
    if (std::aligned_alloc(bad_align, 48) || std::aligned_alloc(16, bad_size)) return 14;
#endif
    return 0;
}

std::atomic<unsigned> births{0};
std::atomic<unsigned> deaths{0};

struct Tracked {
    unsigned value;
    Tracked() : value(0) { births.fetch_add(1); }
    ~Tracked() { deaths.fetch_add(1); }
};

constexpr unsigned count = 4096;
struct Bank {
    Byte* slots[count];
    Tracked* scalar;
    Tracked* array;
    Tracked* placed;
    void* storage;
};

Size extent(unsigned i) {
    // Several pages of one size, mixed tiny runs, a second full-page class
    // and both sides of size-class boundaries.
    if (i < 2816) return 21;
    if (i < 3840) return 1 + (i % 63);
    if (i < count - 120) return 4096;
    const Size boundary = Size(1) << (4 + (i / 3) % 11);
    return boundary + i % 3 - 1;
}

int produce(Bank& bank, unsigned seed) {
    for (unsigned i = 0; i < count; ++i) {
        const Size n = extent(i);
        Byte* p = static_cast<Byte*>(i % 2 ? std::calloc(n, 1) : std::malloc(n));
        if (!aligned(p, alignof(std::max_align_t))) return 15;
        if (i % 2 && !zero(p, n)) return 16;
        fill(p, n, i + seed);
        bank.slots[i] = p;
    }
    bank.scalar = new Tracked;
    bank.array = new Tracked[3];
    bank.storage = std::aligned_alloc(4096, 8192);
    if (!aligned(bank.storage, 4096)) return 17;
    bank.placed = ::new (bank.storage) Tracked;
    bank.scalar->value = seed;
    bank.placed->value = seed + 4;
    for (unsigned i = 0; i < 3; ++i) bank.array[i].value = seed + i + 1;
    return 0;
}

int consume(Bank& bank, unsigned seed) {
    // Odd stride permutes all 4096 indices. Live neighbors must survive
    // reallocations and non-LIFO frees made from another thread.
    for (unsigned k = 0; k < count; ++k) {
        const unsigned i = (k * 389) % count;
        const Size n = extent(i);
        Byte* p = bank.slots[i];
        if (!preserved(p, n, i + seed)) return 18;
        if ((i % 8) == 0) {
            const Size next = (i % 16) ? 65537 : 23;
            p = static_cast<Byte*>(std::realloc(p, next));
            if (!aligned(p, alignof(std::max_align_t))) return 19;
            if (!preserved(p, n < next ? n : next, i + seed)) return 20;
            p[next - 1] = 17;
        }
        std::free(p);
    }
    if (bank.scalar->value != seed || bank.placed->value != seed + 4) return 21;
    for (unsigned i = 0; i < 3; ++i)
        if (bank.array[i].value != seed + i + 1) return 22;
    delete bank.scalar;
    delete[] bank.array;
    bank.placed->~Tracked();
    std::free(bank.storage);
    return 0;
}

struct Exchange {
    Bank banks[2];
    int result[2];
    std::atomic<unsigned> ready{0};
    std::atomic<unsigned> published{0};
    std::atomic<unsigned> failed{0};
};

void rendezvous(std::atomic<unsigned>& gate) {
    gate.fetch_add(1, std::memory_order_acq_rel);
    while (gate.load(std::memory_order_acquire) != 2) std::this_thread::yield();
}

void worker(Exchange* transfer, unsigned lane) {
    rendezvous(transfer->ready);
    int result = consume(transfer->banks[lane], 51 + lane);
    if (!result) result = produce(transfer->banks[lane], 77 + lane);
    if (result) transfer->failed.store(1);
    // Reach this barrier even on a failed C allocation. Once both
    // producers have published their banks, ownership crosses threads.
    rendezvous(transfer->published);
    if (!transfer->failed.load()) {
        const unsigned peer = 1 - lane;
        result = consume(transfer->banks[peer], 77 + peer);
        if (!result) result = produce(transfer->banks[peer], 101 + peer);
    }
    transfer->result[lane] = result;
}

int handoff() {
    Exchange transfers{};
    for (unsigned i = 0; i < 2; ++i) {
        if (int e = produce(transfers.banks[i], 51 + i)) return e;
    }
    std::thread a(worker, &transfers, 0u);
    std::thread b(worker, &transfers, 1u);
    a.join();
    b.join();
    for (unsigned i = 0; i < 2; ++i)
        if (transfers.result[i]) return transfers.result[i];
    for (unsigned i = 0; i < 2; ++i)
        if (int e = consume(transfers.banks[i], 101 + i)) return e;
    return 0;
}
}

int main(int argc, char** argv) {
    if (argc == 2 && argv[1][0] == 'h' && !argv[1][1]) return virtual_limit();
    const bool pressure = argc == 2 && argv[1][0] == 'p' && !argv[1][1];
    if (argc != 1 && !pressure) return 26;
    if (int e = boundaries(pressure)) return e;
    // Pressure is a separate invocation after the full threaded run. Thread
    // startup may need more address space than this deliberately low limit.
    if (pressure) return 42;
    constexpr unsigned waves = 4;
    for (unsigned i = 0; i < waves; ++i)
        if (int e = handoff()) return e;
    // Three hand-offs per bank, two banks per wave, five objects per bank.
    const unsigned expected = waves * 3 * 2 * 5;
    return births.load() == expected && deaths.load() == expected ? 42 : 23;
}
