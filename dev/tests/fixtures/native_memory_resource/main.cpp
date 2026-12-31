// SPDX-License-Identifier: Apache-2.0
#include <memory_resource>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <memory>
#include <utility>
#include <new>
#include <stdexcept>

using Resource = std::pmr::memory_resource;
using Bytes = std::pmr::vector<std::byte>;
static_assert(std::is_constructible_v<Bytes, Resource*>);
static_assert(std::is_move_constructible_v<Bytes>);
static_assert(!std::is_copy_constructible_v<std::pmr::monotonic_buffer_resource>);
static_assert(!std::is_move_constructible_v<std::pmr::monotonic_buffer_resource>);
Resource* default_from_other_unit();
Resource* heap_from_other_unit();

class Ledger final : public Resource {
public:
    bool closed = false;
    unsigned live = 0;
    unsigned refused = 0;
    unsigned blocks = 0;
    std::size_t alignment = 0;
private:
    void* do_allocate(std::size_t count, std::size_t align) override {
        if (closed) {
            ++refused;
            throw std::bad_alloc{};
        }
        auto* block = std::pmr::new_delete_resource()->allocate(count, align);
        live += count;
        alignment = align;
        ++blocks;
        return block;
    }
    void do_deallocate(void* block, std::size_t count, std::size_t align) override {
        live -= count;
        --blocks;
        std::pmr::new_delete_resource()->deallocate(block, count, align);
    }
    bool do_is_equal(const Resource& other) const noexcept override { return this == &other; }
};

int main() {
    Ledger source, target;
    auto* heap = std::pmr::new_delete_resource();
    if (heap != heap_from_other_unit() || heap != default_from_other_unit()) return 1;
    if (std::pmr::set_default_resource(&source) != heap ||
        default_from_other_unit() != &source) return 2;
    {
        Bytes a;
        if (!a.empty() || a.get_allocator().resource() != &source) return 3;
        a.resize(3);
        if (a.size() != 3 || a[0] != std::byte{} || source.alignment != alignof(std::byte)) return 4;
        a[0] = std::byte{42};
        a.reserve(41);
        a.resize(6);
        if (a.capacity() < 41 || a[0] != std::byte{42} || a[5] != std::byte{}) return 5;
        if (std::pmr::set_default_resource(&target) != &source) return 6;
        Bytes b(a);
        if (b.get_allocator().resource() != &target || b.data() == a.data() || b[0] != a[0]) return 7;
        b[0] = std::byte{5};
        auto* ptr = a.data();
        auto cap = a.capacity();
        source.closed = target.closed = true;
        try {
            a.reserve(cap + 1);
            return 8;
        } catch (const std::bad_alloc&) {}
        if (a.data() != ptr || a.size() != 6 || a[0] != std::byte{42} || source.refused != 1) return 9;
        // Buffer move-assignment transfers its resource by rebuilding the vector.
        std::destroy_at(&b);
        std::construct_at(&b, std::move(a));
        if (b.get_allocator().resource() != &source || target.live || !a.empty() || b.data() != ptr)
            return 10;
        target.closed = false;
        Bytes c(&target);
        c = std::move(b);
        if (c.get_allocator().resource() != &target || c[0] != std::byte{42}) return 11;
        c.clear();
        c.resize(1);
        if (c[0] != std::byte{}) return 12;
        if (std::pmr::set_default_resource(nullptr) != &target || default_from_other_unit() != heap)
            return 13;
    }
    if (source.blocks || target.blocks || source.live || target.live || target.refused) return 14;
    try {
        Bytes refused(std::pmr::null_memory_resource());
        refused.resize(1);
        return 15;
    } catch (const std::bad_alloc&) {}
    std::pmr::polymorphic_allocator<unsigned> alloc(&target);
    try {
        (void)alloc.allocate(static_cast<std::size_t>(-1));
        return 16;
    } catch (const std::bad_array_new_length&) {}
    {
        std::pmr::vector<unsigned> values(&target);
        unsigned input[] = {2, 3, 7, 11};
        values.assign(input, input + 4);
        if (values[2] != 7 || target.alignment != alignof(unsigned)) return 17;
        try {
            values.reserve(static_cast<std::size_t>(-1));
            return 18;
        } catch (const std::length_error&) {}
        if (values.size() != 4 || values[3] != 11) return 19;
    }
    if (target.live || target.blocks) return 20;
    {
        alignas(16) unsigned char initial[64];
        std::pmr::monotonic_buffer_resource arena(initial, sizeof(initial), &target);
        if (arena.upstream_resource() != &target) return 21;
        auto* first = arena.allocate(8, 8);
        auto address = reinterpret_cast<std::uintptr_t>(first);
        auto start = reinterpret_cast<std::uintptr_t>(initial);
        if (address < start || address > start + sizeof(initial) - 8 || address % 8 || target.live)
            return 22;
        (void)arena.allocate(128, 8);
        if (!target.live || !target.blocks) return 23;
        arena.release();
        if (target.live || target.blocks || arena.allocate(8, 8) != first) return 24;
        (void)arena.allocate(1024, 16);
        target.closed = true;
        try {
            (void)arena.allocate(8192, 8);
            return 25;
        } catch (const std::bad_alloc&) {}
        if (target.refused != 1) return 26;
    }
    return target.live || target.blocks ? 27 : 42;
}
