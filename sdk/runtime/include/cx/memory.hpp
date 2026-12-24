// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/memory.hpp requires a freestanding target"
#endif
#include <memory>
#include <atomic>
#include <cstddef>
#include <compare>
#include <functional>
#include <type_traits>
#include <utility>

namespace std {
template<class T>
class allocator
{
public:
	using value_type = T;
	using size_type = size_t;
	using difference_type = ptrdiff_t;
	using propagate_on_container_move_assignment = true_type;
	using is_always_equal = true_type;

	constexpr allocator() noexcept = default;
	template<class U>
	constexpr allocator(const allocator<U>&) noexcept
	{}
	[[nodiscard]] constexpr T* allocate(size_t n)
	{
		if (n > size_t(-1) / sizeof(T))
			__builtin_trap();
		auto bytes = n * sizeof(T);
		if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
			if (!is_constant_evaluated())
				return static_cast<T*>(::operator new(bytes, align_val_t(alignof(T))));
		return static_cast<T*>(::operator new(bytes));
	}
	[[nodiscard]] constexpr allocation_result<T*> allocate_at_least(size_t n) { return { allocate(n), n }; }
	constexpr void deallocate(T* data, size_t) noexcept
	{
		if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
			if (!is_constant_evaluated())
				return ::operator delete(data, align_val_t(alignof(T)));
		::operator delete(data);
	}
	template<class U>
	constexpr bool operator==(const allocator<U>&) const noexcept
	{
		return true;
	}
};

template<class T, class... Args>
	requires(!is_array_v<T>)
constexpr unique_ptr<T> make_unique(Args&&... args)
{
	return unique_ptr<T>(new T(std::forward<Args>(args)...));
}
template<class T>
	requires is_unbounded_array_v<T>
constexpr unique_ptr<T> make_unique(size_t n)
{
	return unique_ptr<T>(new remove_extent_t<T>[n]());
}

template<>
class allocator<void>
{
public:
	using value_type = void;
	using size_type = size_t;
	using difference_type = ptrdiff_t;
	using propagate_on_container_move_assignment = true_type;
	using is_always_equal = true_type;
	constexpr allocator() noexcept = default;
	template<class U>
	constexpr allocator(const allocator<U>&) noexcept
	{}
	template<class U>
	constexpr bool operator==(const allocator<U>&) const noexcept
	{
		return true;
	}
};

template<class T>
	requires(!is_array_v<T>)
constexpr unique_ptr<T> make_unique_for_overwrite()
{
	return unique_ptr<T>(new T);
}
template<class T>
	requires is_unbounded_array_v<T>
constexpr unique_ptr<T> make_unique_for_overwrite(size_t n)
{
	return unique_ptr<T>(new remove_extent_t<T>[n]);
}

template<class T>
class shared_ptr;
template<class T>
class weak_ptr;
template<class T>
class enable_shared_from_this;
}

namespace cx::detail::ownership {
using std::ptrdiff_t;
using std::size_t;
template<class T>
inline constexpr unsigned char deleter_tag = 0;

// One implicit weak reference belongs to the entire set of shared owners.
// It stays alive through destruction, even if an embedded weak_ptr releases
// the last explicit weak reference from inside the object's destructor.
struct control
{
	using action = void (*)(control*) noexcept;
	using query = void* (*)(control*, const void*) noexcept;
	action dispose;
	action reclaim;
	query deleter = nullptr;
	long strong = 1, weak = 1;

	constexpr long count() const noexcept
	{
		if consteval
		{
			return strong;
		}
		else
		{
			return __atomic_load_n(&strong, __ATOMIC_RELAXED);
		}
	}
	static constexpr bool acquire(long& n) noexcept
	{
		if consteval
		{
			if (!n)
				return false;
			if (n == __LONG_MAX__)
				__builtin_trap();
			++n;
			return true;
		}
		else
		{
			auto v = __atomic_load_n(&n, __ATOMIC_RELAXED);
			while (v)
			{
				if (v == __LONG_MAX__)
					__builtin_trap();
				if (__atomic_compare_exchange_n(&n, &v, v + 1, true, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
					return true;
			}
			return false;
		}
	}
	static constexpr bool last(long& n) noexcept
	{
		if consteval
		{
			return --n == 0;
		}
		else
		{
			return __atomic_fetch_sub(&n, 1L, __ATOMIC_ACQ_REL) == 1;
		}
	}
	constexpr bool try_lock() noexcept { return acquire(strong); }
	constexpr void retain() noexcept
	{
		if (!try_lock())
			__builtin_trap();
	}
	constexpr void observe() noexcept
	{
		if (!acquire(weak))
			__builtin_trap();
	}
	constexpr void unobserve() noexcept
	{
		if (last(weak))
			reclaim(this);
	}
	constexpr void release() noexcept
	{
		if (last(strong))
		{
			dispose(this);
			unobserve();
		}
	}
};

template<class Block, class A>
using rebound = typename std::allocator_traits<A>::template rebind_alloc<Block>;

template<class Block, class A, class... Args>
constexpr Block* create(const A& alloc, Args&&... args)
{
	rebound<Block, A> a(alloc);
	using traits = std::allocator_traits<decltype(a)>;
	static_assert(std::is_same_v<typename traits::pointer, Block*>,
				  "cxlib++ control blocks require raw allocator pointers");
	Block* memory = traits::allocate(a, 1);
	return std::construct_at(memory, alloc, std::forward<Args>(args)...);
}
template<class Block>
constexpr void deallocate(control* c) noexcept
{
	auto* block = static_cast<Block*>(c);
	rebound<Block, decltype(block->allocator)> a(block->allocator);
	std::destroy_at(block);
	std::allocator_traits<decltype(a)>::deallocate(a, block, 1);
}

template<class P, class D, class A>
struct external final : control
{
	[[no_unique_address]] A allocator;
	[[no_unique_address]] D fn;
	P ptr;
	static constexpr void destroy(control* c) noexcept
	{
		auto* self = static_cast<external*>(c);
		self->fn(self->ptr);
	}
	static constexpr void* find(control* c, const void* type) noexcept
	{
		if (type != &deleter_tag<D>)
			return nullptr;
		return std::addressof(static_cast<external*>(c)->fn);
	}
	constexpr external(const A& a, P p, D&& deleter)
		: control{ destroy, deallocate<external>, find }, allocator(a), fn(std::move(deleter)), ptr(p)
	{}
};

template<class T, class A>
struct combined final : control
{
	[[no_unique_address]] A allocator;
	union
	{
		std::remove_cv_t<T> object;
	};
	static constexpr void destroy(control* c) noexcept
	{
		auto* self = static_cast<combined*>(c);
		std::allocator_traits<A>::destroy(self->allocator, std::addressof(self->object));
	}
	template<class... Args>
	constexpr combined(const A& a, Args&&... args) : control{ destroy, deallocate<combined> }, allocator(a)
	{
		std::allocator_traits<A>::construct(allocator, std::addressof(object), std::forward<Args>(args)...);
	}
	constexpr ~combined() {} // object lifetime ends at the last strong release
};

template<class Y, class T>
concept compatible = std::is_convertible_v<Y*, T*>;
template<class Y, class T>
concept raw_compatible = (!std::is_array_v<T> && std::is_convertible_v<Y*, T*>) ||
	(std::is_array_v<T> && std::is_convertible_v<Y (*)[], std::remove_extent_t<T> (*)[]>);

template<class T, bool Array = std::is_array_v<T>>
struct bounds
{
	constexpr explicit bounds(size_t = 0) {}
	constexpr size_t size() const noexcept { return size_t(-1); }
};
template<class T>
struct bounds<T, true>
{
	size_t n;
	constexpr explicit bounds(size_t known = size_t(-1)) : n(std::extent_v<T> ? std::extent_v<T> : known) {}
	constexpr size_t size() const noexcept { return n; }
};
struct factory;
template<class Pointer>
class atomic_owner;
}

namespace std {
namespace __cx_owner = ::cx::detail::ownership;
template<class T>
class shared_ptr
{
public:
	using element_type = remove_extent_t<T>;
	using weak_type = weak_ptr<T>;

private:
	template<class>
	friend class weak_ptr;
	template<class>
	friend class shared_ptr;
	template<class D, class U>
	friend constexpr D* get_deleter(const shared_ptr<U>&) noexcept;
	friend struct ::cx::detail::ownership::factory;
	element_type* ptr_ = nullptr;
	__cx_owner::control* group_ = nullptr;
	[[no_unique_address]] __cx_owner::bounds<T> length_;
	template<class>
	friend class ::cx::detail::ownership::atomic_owner;

	template<class Y, class U>
	constexpr void enable(Y* p, const enable_shared_from_this<U>* object) noexcept
	{
		if (object && object->self_.expired())
			object->self_ = shared_ptr<U>(*this, const_cast<remove_cv_t<Y>*>(p));
	}
	template<class Y>
	constexpr void bind(Y* p) noexcept
	{
		if constexpr (!is_array_v<T> && requires { enable(p, p); })
			enable(p, p);
	}
	template<class P, class D, class A>
	constexpr void start(P p, D&& d, const A& a)
	{
		using block = __cx_owner::external<P, decay_t<D>, A>;
		group_ = __cx_owner::create<block>(a, p, std::forward<D>(d));
		if constexpr (is_pointer_v<P>)
			bind(p);
	}

public:
	constexpr shared_ptr() noexcept = default;
	constexpr shared_ptr(nullptr_t) noexcept {}
	template<class Y>
		requires __cx_owner::raw_compatible<Y, T>
	constexpr explicit shared_ptr(Y* p) : ptr_(p)
	{
		using owned = conditional_t<is_array_v<T>, Y[], Y>;
		start(p, default_delete<owned>{}, allocator<byte>{});
	}
	template<class Y, class D>
		requires(__cx_owner::raw_compatible<Y, T> && is_invocable_v<D&, Y*>)
	constexpr shared_ptr(Y* p, D d) : ptr_(p)
	{
		start(p, std::move(d), allocator<byte>{});
	}
	template<class D>
		requires is_invocable_v<D&, nullptr_t>
	constexpr shared_ptr(nullptr_t, D d)
	{
		start(nullptr, std::move(d), allocator<byte>{});
	}
	template<class Y, class D, class A>
		requires(__cx_owner::raw_compatible<Y, T> && is_invocable_v<D&, Y*>)
	constexpr shared_ptr(Y* p, D d, A a) : ptr_(p)
	{
		start(p, std::move(d), a);
	}
	template<class D, class A>
		requires is_invocable_v<D&, nullptr_t>
	constexpr shared_ptr(nullptr_t, D d, A a)
	{
		start(nullptr, std::move(d), a);
	}

	template<class Y>
	constexpr shared_ptr(const shared_ptr<Y>& other, element_type* ptr) noexcept : ptr_(ptr), group_(other.group_)
	{
		if (group_)
			group_->retain();
	}
	template<class Y>
	constexpr shared_ptr(shared_ptr<Y>&& other, element_type* ptr) noexcept
		: ptr_(ptr), group_(std::exchange(other.group_, nullptr))
	{
		other.ptr_ = nullptr;
	}
	constexpr shared_ptr(const shared_ptr& other) noexcept
		: ptr_(other.ptr_), group_(other.group_), length_(other.length_)
	{
		if (group_)
			group_->retain();
	}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr shared_ptr(const shared_ptr<Y>& other) noexcept
		: ptr_(other.ptr_), group_(other.group_), length_(other.length_.size())
	{
		if (group_)
			group_->retain();
	}
	constexpr shared_ptr(shared_ptr&& other) noexcept
		: ptr_(std::exchange(other.ptr_, nullptr)), group_(std::exchange(other.group_, nullptr)), length_(other.length_)
	{}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr shared_ptr(shared_ptr<Y>&& other) noexcept
		: ptr_(std::exchange(other.ptr_, nullptr)), group_(std::exchange(other.group_, nullptr)),
		  length_(other.length_.size())
	{}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr explicit shared_ptr(const weak_ptr<Y>& other) : shared_ptr(other.lock())
	{
		if (!group_)
			__builtin_trap();
	}
	template<class Y, class D>
		requires(__cx_owner::compatible<Y, T> && is_convertible_v<typename unique_ptr<Y, D>::pointer, element_type*>)
	constexpr shared_ptr(unique_ptr<Y, D>&& owner)
	{
		if (!owner)
			return;
		auto p = owner.get();
		ptr_ = p;
		if constexpr (is_reference_v<D>)
			start(p, std::ref(owner.get_deleter()), allocator<byte>{});
		else
			start(p, std::move(owner.get_deleter()), allocator<byte>{});
		owner.release();
	}
	constexpr ~shared_ptr()
	{
		if (group_)
			group_->release();
	}
	constexpr shared_ptr& operator=(const shared_ptr& other) noexcept
	{
		shared_ptr(other).swap(*this);
		return *this;
	}
	constexpr shared_ptr& operator=(shared_ptr&& other) noexcept
	{
		shared_ptr(std::move(other)).swap(*this);
		return *this;
	}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr shared_ptr& operator=(const shared_ptr<Y>& other) noexcept
	{
		shared_ptr(other).swap(*this);
		return *this;
	}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr shared_ptr& operator=(shared_ptr<Y>&& other) noexcept
	{
		shared_ptr(std::move(other)).swap(*this);
		return *this;
	}
	template<class Y, class D>
		requires is_constructible_v<shared_ptr, unique_ptr<Y, D>&&>
	constexpr shared_ptr& operator=(unique_ptr<Y, D>&& other)
	{
		shared_ptr(std::move(other)).swap(*this);
		return *this;
	}
	constexpr void swap(shared_ptr& other) noexcept
	{
		std::swap(ptr_, other.ptr_);
		std::swap(group_, other.group_);
		std::swap(length_, other.length_);
	}
	constexpr void reset() noexcept { shared_ptr().swap(*this); }
	template<class Y, class... Args>
		requires is_constructible_v<shared_ptr, Y*, Args...>
	constexpr void reset(Y* p, Args&&... args)
	{
		shared_ptr(p, std::forward<Args>(args)...).swap(*this);
	}
	constexpr element_type* get() const noexcept { return ptr_; }
	constexpr add_lvalue_reference_t<T> operator*() const noexcept
		requires(!is_array_v<T> && !is_void_v<T>)
	{
		if (!ptr_)
			__builtin_trap();
		return *ptr_;
	}
	constexpr T* operator->() const noexcept
		requires(!is_array_v<T>)
	{
		if (!ptr_)
			__builtin_trap();
		return ptr_;
	}
	constexpr add_lvalue_reference_t<element_type> operator[](ptrdiff_t i) const noexcept
		requires is_array_v<T>
	{
		if (!ptr_ || size_t(i) >= length_.size())
			__builtin_trap();
		return ptr_[i];
	}
	constexpr explicit operator bool() const noexcept { return ptr_ != nullptr; }
	template<class U>
	bool owner_before(const shared_ptr<U>& other) const noexcept
	{
		return std::less<const void*>{}(group_, other.group_);
	}
	template<class U>
	bool owner_before(const weak_ptr<U>& other) const noexcept
	{
		return std::less<const void*>{}(group_, other.group_);
	}
	size_t owner_hash() const noexcept { return reinterpret_cast<size_t>(group_); }
	template<class U>
	constexpr bool owner_equal(const shared_ptr<U>& other) const noexcept
	{
		return group_ == other.group_;
	}
	template<class U>
	constexpr bool owner_equal(const weak_ptr<U>& other) const noexcept
	{
		return group_ == other.group_;
	}
	constexpr long use_count() const noexcept { return group_ ? group_->count() : 0; }
};
template<class T>
shared_ptr(weak_ptr<T>) -> shared_ptr<T>;
template<class T, class D>
shared_ptr(unique_ptr<T, D>) -> shared_ptr<T>;

template<class T>
class weak_ptr
{
public:
	using element_type = remove_extent_t<T>;

private:
	template<class>
	friend class weak_ptr;
	template<class>
	friend class shared_ptr;
	element_type* ptr_ = nullptr;
	__cx_owner::control* group_ = nullptr;
	[[no_unique_address]] __cx_owner::bounds<T> length_;
	template<class>
	friend class ::cx::detail::ownership::atomic_owner;

public:
	constexpr weak_ptr() noexcept = default;
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr weak_ptr(const shared_ptr<Y>& other) noexcept
		: ptr_(other.ptr_), group_(other.group_), length_(other.length_.size())
	{
		if (group_)
			group_->observe();
	}
	constexpr weak_ptr(const weak_ptr& other) noexcept : ptr_(other.ptr_), group_(other.group_), length_(other.length_)
	{
		if (group_)
			group_->observe();
	}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr weak_ptr(const weak_ptr<Y>& other) noexcept : group_(other.group_), length_(other.length_.size())
	{
		// Pointer adjustment to a virtual base may read the object's vptr.
		// Keep the source alive across that conversion, or leave ptr_ null.
		auto hold = other.lock();
		ptr_ = hold.get();
		if (group_)
			group_->observe();
	}
	constexpr weak_ptr(weak_ptr&& other) noexcept
		: ptr_(std::exchange(other.ptr_, nullptr)), group_(std::exchange(other.group_, nullptr)), length_(other.length_)
	{}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr weak_ptr(weak_ptr<Y>&& other) noexcept : weak_ptr(other)
	{
		other.reset();
	}
	constexpr ~weak_ptr()
	{
		if (group_)
			group_->unobserve();
	}
	constexpr weak_ptr& operator=(const weak_ptr& other) noexcept
	{
		weak_ptr(other).swap(*this);
		return *this;
	}
	constexpr weak_ptr& operator=(weak_ptr&& other) noexcept
	{
		weak_ptr(std::move(other)).swap(*this);
		return *this;
	}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr weak_ptr& operator=(const weak_ptr<Y>& other) noexcept
	{
		weak_ptr(other).swap(*this);
		return *this;
	}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr weak_ptr& operator=(weak_ptr<Y>&& other) noexcept
	{
		weak_ptr(std::move(other)).swap(*this);
		return *this;
	}
	template<class Y>
		requires __cx_owner::compatible<Y, T>
	constexpr weak_ptr& operator=(const shared_ptr<Y>& other) noexcept
	{
		weak_ptr(other).swap(*this);
		return *this;
	}
	constexpr void swap(weak_ptr& other) noexcept
	{
		std::swap(ptr_, other.ptr_);
		std::swap(group_, other.group_);
		std::swap(length_, other.length_);
	}
	constexpr void reset() noexcept { weak_ptr().swap(*this); }
	constexpr bool expired() const noexcept { return use_count() == 0; }
	constexpr shared_ptr<T> lock() const noexcept
	{
		shared_ptr<T> result;
		if (group_ && group_->try_lock())
		{
			result.ptr_ = ptr_;
			result.group_ = group_;
			result.length_ = length_;
		}
		return result;
	}
	template<class U>
	bool owner_before(const shared_ptr<U>& other) const noexcept
	{
		return std::less<const void*>{}(group_, other.group_);
	}
	template<class U>
	bool owner_before(const weak_ptr<U>& other) const noexcept
	{
		return std::less<const void*>{}(group_, other.group_);
	}
	size_t owner_hash() const noexcept { return reinterpret_cast<size_t>(group_); }
	template<class U>
	constexpr bool owner_equal(const shared_ptr<U>& other) const noexcept
	{
		return group_ == other.group_;
	}
	template<class U>
	constexpr bool owner_equal(const weak_ptr<U>& other) const noexcept
	{
		return group_ == other.group_;
	}
	constexpr long use_count() const noexcept { return group_ ? group_->count() : 0; }
};
template<class T>
weak_ptr(shared_ptr<T>) -> weak_ptr<T>;

template<class T>
class enable_shared_from_this
{
	template<class>
	friend class shared_ptr;
	mutable weak_ptr<T> self_;

protected:
	constexpr enable_shared_from_this() noexcept = default;
	constexpr enable_shared_from_this(const enable_shared_from_this&) noexcept {}
	constexpr enable_shared_from_this& operator=(const enable_shared_from_this&) noexcept { return *this; }
	constexpr ~enable_shared_from_this() = default;

public:
	constexpr shared_ptr<T> shared_from_this() { return shared_ptr<T>(self_); }
	constexpr shared_ptr<const T> shared_from_this() const { return shared_ptr<const T>(self_); }
	constexpr weak_ptr<T> weak_from_this() noexcept { return self_; }
	constexpr weak_ptr<const T> weak_from_this() const noexcept { return self_; }
};
}

namespace cx::detail::ownership {
template<class E, class A>
struct release_array
{
	[[no_unique_address]] A allocator;
	size_t count;
	constexpr void operator()(E* ptr) noexcept
	{
		for (auto n = count; n > 0; --n)
			std::allocator_traits<A>::destroy(allocator, ptr + n - 1);
		std::allocator_traits<A>::deallocate(allocator, ptr, count);
	}
};

struct factory
{
	template<class T, class A, class... Args>
	static constexpr std::shared_ptr<T> single(const A& alloc, Args&&... args)
	{
		using block = combined<T, A>;
		auto* c = create<block>(alloc, std::forward<Args>(args)...);
		std::shared_ptr<T> owner;
		owner.ptr_ = std::addressof(c->object);
		owner.group_ = c;
		owner.bind(owner.ptr_);
		return owner;
	}
	template<class T, class A, class... Args>
	static constexpr std::shared_ptr<T> array(const A& alloc, size_t n, const Args&... args)
	{
		using E = std::remove_cv_t<std::remove_extent_t<T>>;
		using elements = rebound<E, A>;
		using traits = std::allocator_traits<elements>;
		elements a(alloc);
		E* ptr = traits::allocate(a, n);
		for (size_t i = 0; i < n; ++i)
			traits::construct(a, ptr + i, args...);
		std::shared_ptr<T> result(ptr, release_array<E, elements>{ a, n }, alloc);
		result.length_.n = n;
		return result;
	}
	template<class T>
	static constexpr std::shared_ptr<T> overwrite(size_t n)
	{
		using E = std::remove_extent_t<T>;
		std::shared_ptr<T> result(new E[n]);
		result.length_.n = n;
		return result;
	}
};
}
namespace std {
template<class T, class A, class... Args>
	requires(!is_array_v<T>)
constexpr shared_ptr<T> allocate_shared(const A& a, Args&&... args)
{
	return __cx_owner::factory::single<T>(a, std::forward<Args>(args)...);
}
template<class T, class A>
	requires is_unbounded_array_v<T>
constexpr shared_ptr<T> allocate_shared(const A& a, size_t n)
{
	return __cx_owner::factory::array<T>(a, n);
}
template<class T, class A>
	requires is_unbounded_array_v<T>
constexpr shared_ptr<T> allocate_shared(const A& a, size_t n, const remove_extent_t<T>& value)
{
	return __cx_owner::factory::array<T>(a, n, value);
}
template<class T, class A>
	requires is_bounded_array_v<T>
constexpr shared_ptr<T> allocate_shared(const A& a)
{
	return __cx_owner::factory::array<T>(a, extent_v<T>);
}
template<class T, class A>
	requires is_bounded_array_v<T>
constexpr shared_ptr<T> allocate_shared(const A& a, const remove_extent_t<T>& value)
{
	return __cx_owner::factory::array<T>(a, extent_v<T>, value);
}
template<class T, class... Args>
	requires(!is_array_v<T>)
constexpr shared_ptr<T> make_shared(Args&&... args)
{
	return std::allocate_shared<T>(allocator<remove_cv_t<T>>{}, std::forward<Args>(args)...);
}
template<class T>
	requires is_unbounded_array_v<T>
constexpr shared_ptr<T> make_shared(size_t n)
{
	return std::allocate_shared<T>(allocator<byte>{}, n);
}
template<class T>
	requires is_unbounded_array_v<T>
constexpr shared_ptr<T> make_shared(size_t n, const remove_extent_t<T>& value)
{
	return std::allocate_shared<T>(allocator<byte>{}, n, value);
}
template<class T>
	requires is_bounded_array_v<T>
constexpr shared_ptr<T> make_shared()
{
	return std::allocate_shared<T>(allocator<byte>{});
}
template<class T>
	requires is_bounded_array_v<T>
constexpr shared_ptr<T> make_shared(const remove_extent_t<T>& value)
{
	return std::allocate_shared<T>(allocator<byte>{}, value);
}

template<class T>
	requires(!is_unbounded_array_v<T>)
constexpr shared_ptr<T> make_shared_for_overwrite()
{
	if constexpr (is_array_v<T>)
		return __cx_owner::factory::overwrite<T>(extent_v<T>);
	else
		return shared_ptr<T>(new T);
}
template<class T>
	requires is_unbounded_array_v<T>
constexpr shared_ptr<T> make_shared_for_overwrite(size_t n)
{
	return __cx_owner::factory::overwrite<T>(n);
}
template<class T, class U>
constexpr bool operator==(const shared_ptr<T>& a, const shared_ptr<U>& b) noexcept
{
	return a.get() == b.get();
}
template<class T>
constexpr bool operator==(const shared_ptr<T>& a, nullptr_t) noexcept
{
	return !a;
}
template<class T, class U>
constexpr strong_ordering operator<=>(const shared_ptr<T>& a, const shared_ptr<U>& b) noexcept
{
	return compare_three_way{}(a.get(), b.get());
}
template<class T>
constexpr strong_ordering operator<=>(const shared_ptr<T>& a, nullptr_t) noexcept
{
	return compare_three_way{}(a.get(), static_cast<typename shared_ptr<T>::element_type*>(nullptr));
}
template<class T>
constexpr void swap(shared_ptr<T>& a, shared_ptr<T>& b) noexcept
{
	a.swap(b);
}
template<class T>
constexpr void swap(weak_ptr<T>& a, weak_ptr<T>& b) noexcept
{
	a.swap(b);
}
template<class D, class T>
constexpr D* get_deleter(const shared_ptr<T>& a) noexcept
{
	auto* c = a.group_;
	return c && c->deleter ? static_cast<D*>(c->deleter(c, &__cx_owner::deleter_tag<D>)) : nullptr;
}
template<class T, class U>
constexpr shared_ptr<T> static_pointer_cast(const shared_ptr<U>& owner) noexcept
{
	return shared_ptr<T>(owner, static_cast<typename shared_ptr<T>::element_type*>(owner.get()));
}
template<class T, class U>
constexpr shared_ptr<T> static_pointer_cast(shared_ptr<U>&& owner) noexcept
{
	auto* p = static_cast<typename shared_ptr<T>::element_type*>(owner.get());
	return shared_ptr<T>(std::move(owner), p);
}
template<class T, class U>
constexpr shared_ptr<T> const_pointer_cast(const shared_ptr<U>& owner) noexcept
{
	return shared_ptr<T>(owner, const_cast<typename shared_ptr<T>::element_type*>(owner.get()));
}
template<class T, class U>
constexpr shared_ptr<T> const_pointer_cast(shared_ptr<U>&& owner) noexcept
{
	auto* p = const_cast<typename shared_ptr<T>::element_type*>(owner.get());
	return shared_ptr<T>(std::move(owner), p);
}
template<class T, class U>
constexpr shared_ptr<T> reinterpret_pointer_cast(const shared_ptr<U>& owner) noexcept
{
	return shared_ptr<T>(owner, reinterpret_cast<typename shared_ptr<T>::element_type*>(owner.get()));
}
template<class T, class U>
constexpr shared_ptr<T> reinterpret_pointer_cast(shared_ptr<U>&& owner) noexcept
{
	auto* p = reinterpret_cast<typename shared_ptr<T>::element_type*>(owner.get());
	return shared_ptr<T>(std::move(owner), p);
}

template<class T = void>
struct owner_less
{
	using is_transparent = void;
	template<class P, class Q>
	bool operator()(const P& p, const Q& q) const noexcept
	{
		return p.owner_before(q);
	}
};
struct owner_equal
{
	using is_transparent = void;
	template<class P, class Q>
	constexpr bool operator()(const P& p, const Q& q) const noexcept
	{
		return p.owner_equal(q);
	}
};
struct owner_hash
{
	using is_transparent = void;
	template<class P>
	size_t operator()(const P& p) const noexcept
	{
		return p.owner_hash();
	}
};
template<class T>
struct hash<shared_ptr<T>>
{
	size_t operator()(const shared_ptr<T>& p) const noexcept
	{
		return hash<typename shared_ptr<T>::element_type*>{}(p.get());
	}
};
}

// A small synchronized specialization for platforms without a lock-free
// two-word compare/exchange. Consolidate all access behind a sequentially
// consistent exchange, including weaker requested orders. Never invoke an
// object's destructor or deleter while holding the internal lock.
extern "C" void cxcrt_wait32(const unsigned*, unsigned) noexcept;
extern "C" void cxcrt_wake32(const unsigned*, bool) noexcept;
namespace cx::detail::ownership {
template<class Pointer>
class atomic_owner
{
	mutable unsigned char busy_ = 0;
	unsigned generation_ = 0;
	Pointer current_;
	constexpr static bool equivalent(const Pointer& a, const Pointer& b) noexcept
	{
		return a.ptr_ == b.ptr_ && a.group_ == b.group_;
	}
	void enter() const noexcept
	{
		while (__atomic_test_and_set(&busy_, __ATOMIC_SEQ_CST))
			__builtin_ia32_pause();
	}
	void leave() const noexcept { __atomic_clear(&busy_, __ATOMIC_SEQ_CST); }

public:
	using value_type = Pointer;
	static constexpr bool is_always_lock_free = false;
	bool is_lock_free() const noexcept { return false; }
	constexpr atomic_owner() noexcept = default;
	constexpr atomic_owner(Pointer initial) noexcept : current_(std::move(initial)) {}
	atomic_owner(const atomic_owner&) = delete;
	atomic_owner& operator=(const atomic_owner&) = delete;
	void store(Pointer next, std::memory_order = std::memory_order_seq_cst) noexcept
	{
		enter();
		current_.swap(next);
		leave();
	}
	void operator=(Pointer next) noexcept { store(std::move(next)); }
	Pointer load(std::memory_order = std::memory_order_seq_cst) const noexcept
	{
		enter();
		Pointer snapshot = current_;
		leave();
		return snapshot;
	}
	operator Pointer() const noexcept { return load(); }
	Pointer exchange(Pointer next, std::memory_order = std::memory_order_seq_cst) noexcept
	{
		enter();
		current_.swap(next);
		leave();
		return next;
	}
	bool compare_exchange_strong(Pointer& expected, Pointer desired, std::memory_order, std::memory_order) noexcept
	{
		enter();
		if (equivalent(current_, expected))
		{
			current_.swap(desired);
			leave();
			return true;
		}
		Pointer actual = current_;
		leave();
		expected.swap(actual);
		return false;
	}
	bool compare_exchange_strong(Pointer& expected, Pointer desired,
								 std::memory_order order = std::memory_order_seq_cst) noexcept
	{
		return compare_exchange_strong(expected, std::move(desired), order, std::memory_order_relaxed);
	}
	bool compare_exchange_weak(Pointer& expected, Pointer desired, std::memory_order success,
							   std::memory_order failure) noexcept
	{
		return compare_exchange_strong(expected, std::move(desired), success, failure);
	}
	bool compare_exchange_weak(Pointer& expected, Pointer desired,
							   std::memory_order order = std::memory_order_seq_cst) noexcept
	{
		return compare_exchange_strong(expected, std::move(desired), order);
	}
	void wait(Pointer old, std::memory_order = std::memory_order_seq_cst) const noexcept
	{
		for (;;)
		{
			enter();
			const bool same = equivalent(current_, old);
			const unsigned before = __atomic_load_n(&generation_, __ATOMIC_ACQUIRE);
			leave();
			if (!same)
				return;
			// The OS compares before sleeping. It is safe for notify to
			// race between releasing the lock and entering the kernel.
			cxcrt_wait32(&generation_, before);
		}
	}
	void notify_one() noexcept
	{
		__atomic_add_fetch(&generation_, 1u, __ATOMIC_RELEASE);
		cxcrt_wake32(&generation_, false);
	}
	void notify_all() noexcept
	{
		__atomic_add_fetch(&generation_, 1u, __ATOMIC_RELEASE);
		cxcrt_wake32(&generation_, true);
	}
};
}
namespace std {
template<class T>
struct atomic<shared_ptr<T>> : __cx_owner::atomic_owner<shared_ptr<T>>
{
	using __cx_owner::atomic_owner<shared_ptr<T>>::atomic_owner;
	using __cx_owner::atomic_owner<shared_ptr<T>>::operator=;
	constexpr atomic(nullptr_t) noexcept {}
};
template<class T>
struct atomic<weak_ptr<T>> : __cx_owner::atomic_owner<weak_ptr<T>>
{
	using __cx_owner::atomic_owner<weak_ptr<T>>::atomic_owner;
	using __cx_owner::atomic_owner<weak_ptr<T>>::operator=;
};
}
