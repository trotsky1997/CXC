// SPDX-License-Identifier: Apache-2.0
#include <memory>
#include <type_traits>
#include <utility>
#include <cx/out_ptr.hpp>

namespace {
int failures = 0;
void expect(bool condition) { if (!condition) ++failures; }

constexpr void create(int** p) { *p = new int(9); }
constexpr void unchanged(int**) {}
constexpr void modify(int** p) { **p *= 2; }
constexpr void consume(int** p) { delete *p; *p = nullptr; }
constexpr void fail(int** p) { *p = nullptr; }

constexpr bool typed_flows()
{
	std::unique_ptr<int> owner;
	create(std::out_ptr(owner));
	if (!owner || *owner != 9) return false;
	modify(std::inout_ptr(owner));
	if (*owner != 18) return false;
	auto moved = std::move(owner);
	unchanged(std::inout_ptr(moved));
	if (owner || !moved || *moved != 18) return false;
	consume(std::inout_ptr(moved));
	if (moved) return false;
	int* raw = nullptr;
	create(std::out_ptr(raw));
	modify(std::inout_ptr(raw));
	if (!raw || *raw != 18) { delete raw; return false; }
	consume(std::inout_ptr(raw));
	return raw == nullptr;
}
static_assert(typed_flows());

struct tracked
{
	inline static int live = 0;
	int value;
	explicit tracked(int n) : value(n) { ++live; }
	~tracked() { --live; }
};
void create_tracked(tracked** p) { *p = new tracked(7); }
void fail_tracked(tracked**) {}
void replace_tracked(tracked** p) { delete *p; *p = new tracked(11); }
struct counting_deleter
{
	int* count;
	void operator()(tracked* p) const noexcept { ++*count; delete p; }
};
void create_erased(void** p) { *p = new int(23); }
void modify_erased(void** p) { *static_cast<int*>(*p) = 31; }

struct reconstruct_owner
{
	using element_type = int;
	int* p = nullptr;
	reconstruct_owner() = default;
	explicit reconstruct_owner(int* q, int adjustment) : p(q) { if (p) *p += adjustment; }
	reconstruct_owner(const reconstruct_owner&) = delete;
	reconstruct_owner& operator=(const reconstruct_owner&) = delete;
	reconstruct_owner(reconstruct_owner&& other) noexcept : p(std::exchange(other.p, nullptr)) {}
	reconstruct_owner& operator=(reconstruct_owner&& other) noexcept
	{
		if (this != &other) { delete p; p = std::exchange(other.p, nullptr); }
		return *this;
	}
	~reconstruct_owner() { delete p; }
};
static_assert(!std::is_copy_constructible_v<decltype(std::out_ptr(std::declval<int*&>()))>);
static_assert(!std::is_move_constructible_v<decltype(std::inout_ptr(std::declval<std::unique_ptr<int>&>()))>);
static_assert(std::is_convertible_v<decltype(std::out_ptr(std::declval<int*&>())), int**>);
static_assert(std::is_convertible_v<decltype(std::out_ptr<void*>(std::declval<int*&>())), void**>);
}

int main()
{
	expect(typed_flows());
	{
		auto owner = std::make_unique<tracked>(1);
		create_tracked(std::out_ptr(owner));
		expect(tracked::live == 1 && owner && owner->value == 7);
		fail_tracked(std::inout_ptr(owner));
		expect(tracked::live == 1 && owner && owner->value == 7);
		replace_tracked(std::inout_ptr(owner));
		expect(tracked::live == 1 && owner && owner->value == 11);
		fail_tracked(std::out_ptr(owner));
		expect(!owner && tracked::live == 0);
	}
	{
		int deleted = 0;
		std::shared_ptr<tracked> owner;
		create_tracked(std::out_ptr(owner, counting_deleter{&deleted}));
		auto copy = owner;
		expect(owner && owner->value == 7 && owner.use_count() == 2);
		fail_tracked(std::out_ptr(owner, counting_deleter{&deleted}));
		expect(!owner && copy && deleted == 0);
		copy.reset();
		expect(deleted == 1 && tracked::live == 0);
	}
	{
		std::unique_ptr<int> owner;
		create_erased(std::out_ptr(owner));
		expect(owner && *owner == 23);
		modify_erased(std::inout_ptr(owner));
		expect(owner && *owner == 31);
		create_erased(std::out_ptr<void*>(owner));
		expect(owner && *owner == 23);
		int* raw = nullptr;
		create_erased(std::out_ptr<void*>(raw));
		expect(raw && *raw == 23);
		auto old = raw;
		fail(std::out_ptr(raw));
		delete old;
		// Release the allocation before replacing the raw pointer.
		// Raw pointer adapters do not own or delete the previous allocation.
		expect(raw == nullptr);
	}
	{
		reconstruct_owner owner;
		create(std::out_ptr(owner, 3));
		expect(owner.p && *owner.p == 12);
	}
	return failures ? 1 : 0;
}
