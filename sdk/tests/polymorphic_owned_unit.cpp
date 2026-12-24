// SPDX-License-Identifier: Apache-2.0
#include <cx/polymorphic.hpp>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>

namespace {
int failures = 0;
void expect(bool ok) { if (!ok) ++failures; }

struct base {
    virtual int read() const = 0;
    virtual void set(int) = 0;
    virtual ~base() = default;
};
struct first : base {
    inline static int live = 0;
    inline static bool fail_copy = false;
    int n;
    explicit first(int v) : n(v) { ++live; }
    first(const first& o) : n(o.n) {
#if defined(__cpp_exceptions)
        if (fail_copy) throw 17;
#endif
        ++live;
    }
    ~first() override { --live; }
    int read() const override { return n; }
    void set(int v) override { n = v; }
};
struct alignas(64) second : base {
    int n;
    explicit second(int v) : n(v) {}
    int read() const override { return n * 2; }
    void set(int v) override { n = v; }
};
struct allocation_log {
    inline static int outstanding = 0;
    inline static int wrong_owner = 0;
};
template<class T>
struct tracked_allocator {
    using value_type = T;
    using propagate_on_container_copy_assignment = std::false_type;
    using propagate_on_container_move_assignment = std::false_type;
    using propagate_on_container_swap = std::false_type;
    using is_always_equal = std::false_type;
    int id;
    tracked_allocator() : id(0) {}
    explicit tracked_allocator(int v) : id(v) {}
    template<class U> tracked_allocator(const tracked_allocator<U>& a) : id(a.id) {}
    T* allocate(std::size_t n) {
        // Prefix storage is unnecessary: the allocation registry tracks ownership.
        T* p = std::allocator<T>{}.allocate(n);
        record(p, id);
        ++allocation_log::outstanding;
        return p;
    }
    void deallocate(T* p, std::size_t n) noexcept {
        if (!remove(p, id)) ++allocation_log::wrong_owner;
        --allocation_log::outstanding;
        std::allocator<T>{}.deallocate(p, n);
    }
    struct entry { void* p; int owner; };
    static entry* entries() { static entry slots[64]{}; return slots; }
    static void record(void* p, int owner) {
        // Registry is shared across all rebound allocator types below.
        registry::record(p, owner);
    }
    static bool remove(void* p, int owner) { return registry::remove(p, owner); }
    struct registry {
        struct slot { void* p; int owner; };
        static slot* slots() { static slot data[64]{}; return data; }
        static void record(void* p, int owner) {
            for (int i = 0; i < 64; ++i) if (!slots()[i].p) {
                slots()[i] = {p, owner}; return;
            }
            __builtin_trap();
        }
        static bool remove(void* p, int owner) {
            for (int i = 0; i < 64; ++i) if (slots()[i].p == p) {
                bool ok = slots()[i].owner == owner;
                slots()[i] = {}; return ok;
            }
            return false;
        }
    };
    template<class U> bool operator==(const tracked_allocator<U>& a) const noexcept { return id == a.id; }
};

using owner = cx::polymorphic<base, tracked_allocator<base>>;
static_assert(!std::is_default_constructible_v<owner>);
static_assert(std::is_copy_constructible_v<owner>);
static_assert(std::is_same_v<decltype(*std::declval<const owner&>()), const base&>);
static_assert(std::is_same_v<decltype(std::declval<const owner&>().get()), const base*>);
}

int main() {
    using A = tracked_allocator<base>;
    {
        owner original(std::allocator_arg, A(1), std::in_place_type<first>, 7);
        owner copy(original);
        expect(first::live == 2 && copy.get() != original.get());
        copy->set(11);
        expect(original->read() == 7 && (*copy).read() == 11);
        owner different(std::allocator_arg, A(2), std::in_place_type<second>, 4);
        expect(reinterpret_cast<std::uintptr_t>(different.get()) % 64 == 0);
        different = original;
        expect(different.get_allocator().id == 2 && different->read() == 7);
        different->set(13);
        owner moved(std::move(copy));
        expect(!copy && copy.valueless_after_move() && moved->read() == 11);
        copy.emplace<second>(3);
        expect(copy->read() == 6);
        auto* address = original.get();
        owner transferred(std::allocator_arg, A(1), std::move(original));
        expect(!original && transferred.get() == address);
        different = std::move(transferred);
        expect(!transferred && different.get_allocator().id == 2 && different->read() == 7);
        swap(copy, different);
        expect(copy.get_allocator().id == 1 && copy->read() == 7);
        expect(different.get_allocator().id == 2 && different->read() == 6);
#if defined(__cpp_exceptions)
        first::fail_copy = true;
        bool caught = false;
        try { different = copy; } catch (int n) { caught = n == 17; }
        first::fail_copy = false;
        expect(caught && different->read() == 6);
        first::fail_copy = true;
        caught = false;
        try { different = std::move(copy); } catch (int n) { caught = n == 17; }
        first::fail_copy = false;
        expect(caught && copy->read() == 7 && different->read() == 6);
        first::fail_copy = true;
        caught = false;
        try { swap(copy, different); } catch (int n) { caught = n == 17; }
        first::fail_copy = false;
        expect(caught && copy->read() == 7 && different->read() == 6);
#endif
        moved.reset();
        expect(!moved && moved.get() == nullptr);
        owner empty(moved);
        expect(!empty);
        moved = copy;
        expect(moved && moved->read() == 7 && moved.get() != copy.get());
        moved = moved;
        moved = std::move(moved);
        expect(moved->read() == 7);
    }
    expect(first::live == 0);
    expect(allocation_log::outstanding == 0 && allocation_log::wrong_owner == 0);
    {
        cx::polymorphic<base> value(first(9));
        cx::polymorphic<base> copy(value);
        expect(copy->read() == 9 && copy.get() != value.get());
        value.emplace<second>(5);
        expect(value->read() == 10 && copy->read() == 9);
    }
    expect(first::live == 0);
    return failures ? 1 : 0;
}
