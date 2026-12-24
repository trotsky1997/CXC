// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <concepts>
#include <coroutine>
#include <cstddef>
#include <exception>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <type_traits>
#include <utility>
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
#include <stdexcept>
#endif

// A native generator implementation with recursive elements_of delegation.
// A platform providing elements_of independently of generator can define
// CX_STDLIB_HAS_RANGES_ELEMENTS_OF to use its declaration.
#if !defined(__cpp_lib_generator)
#if !defined(CX_STDLIB_HAS_RANGES_ELEMENTS_OF) && \
    !(defined(_GLIBCXX_BITS_ELEMENTS_OF) && defined(__glibcxx_generator) && defined(__glibcxx_ranges))
namespace std::ranges {
template<class R, class Allocator = allocator<byte>>
struct elements_of
{
	[[no_unique_address]] R range;
	[[no_unique_address]] Allocator allocator = Allocator();
};

template<class R, class Allocator = allocator<byte>>
elements_of(R&&, Allocator = Allocator()) -> elements_of<R&&, Allocator>;
}
#endif

namespace cx::detail {
// All generator specializations share the same transfer chain. Only the
// root's active and current members are read by an external iterator.
struct generator_frame
{
	std::coroutine_handle<> self{};
	generator_frame* root = this;
	generator_frame* parent = nullptr;
	generator_frame* active = this;
	const void* current = nullptr;
	const void* (*convert)(generator_frame*, const void*) = nullptr;
	void* conversion_context = nullptr;
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
	std::exception_ptr error{};
#endif

	void publish(const void* value)
	{
		auto* frame = this;
		while (frame->parent)
		{
			value = frame->convert(frame, value);
			frame = frame->parent;
		}
		frame->current = value;
	}
};

template<class T>
inline constexpr bool is_generator = false;
}

namespace std {
template<class Ref, class V = void, class Allocator = void>
class generator;
}

namespace cx::detail {
template<class R, class V, class A>
inline constexpr bool is_generator<std::generator<R, V, A>> = true;
}

namespace std {
template<class Ref, class V, class Allocator>
class generator
{
public:
	using value_type = conditional_t<is_void_v<V>, remove_cvref_t<Ref>, V>;
	using reference = conditional_t<is_void_v<V>, Ref&&, Ref>;
	using yielded = conditional_t<is_reference_v<reference>, reference, const reference&>;

private:
	static_assert(is_void_v<Allocator>, "custom generator allocators are not supported");
	static_assert(is_object_v<value_type> && same_as<value_type, remove_cv_t<value_type>>);
	static_assert(is_reference_v<reference> || same_as<remove_cv_t<reference>, value_type>);
	static_assert(is_object_v<remove_reference_t<yielded>>);
	using element_type = remove_reference_t<yielded>;
	using frame = ::cx::detail::generator_frame;
	template<class, class, class> friend class generator;

public:
	struct promise_type;

private:
	using handle_type = coroutine_handle<promise_type>;

	static void rethrow_error(frame* f)
	{
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
		if (f->error)
			rethrow_exception(f->error);
#else
		(void)f;
#endif
	}

	// The awaiter owns the delegated frame. Conversion storage is needed
	// when the child's reference cannot bind directly to the parent's type.
	template<class Child>
	struct delegate_awaiter
	{
		using child_reference = typename Child::reference;
		using child_element = remove_reference_t<typename Child::yielded>;
		using stored_type = remove_cv_t<element_type>;
		static constexpr bool direct =
			is_convertible_v<child_element*, element_type*> &&
			is_convertible_v<child_reference, yielded>;
		struct no_storage {};
		using storage_type = conditional_t<direct, no_storage, optional<stored_type>>;
		typename Child::handle_type child;
		[[no_unique_address]] storage_type storage;

		explicit delegate_awaiter(Child&& source)
			: child(source.release_for_delegation()) {}
		delegate_awaiter(const delegate_awaiter&) = delete;
		~delegate_awaiter() { if (child) child.destroy(); }

		static const void* convert_value(frame* f, const void* p)
		{
			auto* source = static_cast<child_element*>(const_cast<void*>(p));
			if constexpr (direct)
				return static_cast<element_type*>(source);
			else
			{
				auto& slot = *static_cast<storage_type*>(f->conversion_context);
				slot.emplace(static_cast<child_reference>(*source));
				return addressof(*slot);
			}
		}

		bool await_ready() const noexcept { return !child; }
		coroutine_handle<> await_suspend(handle_type parent) noexcept
		{
			auto& p = parent.promise();
			auto& c = child.promise();
			c.parent = addressof(p);
			c.root = p.root;
			c.convert = &convert_value;
			c.conversion_context = addressof(storage);
			p.root->active = addressof(c);
			return child;
		}
		void await_resume()
		{
			if (child)
				rethrow_error(addressof(child.promise()));
		}
	};

	template<class R>
	static generator from_range(R range)
	{
		for (auto&& value : range)
			co_yield forward<decltype(value)>(value);
	}

	handle_type release_for_delegation()
	{
		if (started_)
		{
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
			throw logic_error("cannot delegate a started generator");
#else
			terminate();
#endif
		}
		return exchange(handle_, {});
	}

public:
	struct promise_type : frame
	{
		generator get_return_object() noexcept
		{
			this->self = handle_type::from_promise(*this);
			return generator(handle_type::from_promise(*this));
		}

		suspend_always initial_suspend() const noexcept { return {}; }
		struct final_awaiter
		{
			bool await_ready() const noexcept { return false; }
			coroutine_handle<> await_suspend(handle_type h) const noexcept
			{
				auto& p = h.promise();
				if (p.parent)
				{
					p.root->active = p.parent;
					return p.parent->self;
				}
				return noop_coroutine();
			}
			void await_resume() const noexcept {}
		};
		final_awaiter final_suspend() const noexcept { return {}; }
		void return_void() const noexcept {}
		void unhandled_exception() noexcept
		{
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
			this->error = current_exception();
#else
			terminate();
#endif
		}

		suspend_always yield_value(yielded value)
		{
			this->publish(addressof(value));
			return {};
		}

		struct copy_awaiter
		{
			value_type value;
			bool await_ready() const noexcept { return false; }
			void await_suspend(handle_type h)
			{
				h.promise().publish(addressof(value));
			}
			void await_resume() const noexcept {}
		};

		copy_awaiter yield_value(const value_type& value)
			requires (is_rvalue_reference_v<yielded> &&
				  same_as<remove_cv_t<element_type>, value_type> &&
				  is_copy_constructible_v<value_type>)
		{
			return copy_awaiter{value};
		}

		template<class R, class A>
			requires (::cx::detail::is_generator<remove_cvref_t<R>> &&
				  !is_lvalue_reference_v<R> &&
				  convertible_to<typename remove_cvref_t<R>::reference, yielded> &&
				  (is_convertible_v<remove_reference_t<typename remove_cvref_t<R>::yielded>*, element_type*> ||
				   constructible_from<remove_cv_t<element_type>, typename remove_cvref_t<R>::reference>))
		auto yield_value(ranges::elements_of<R, A> nested)
		{
			using child_type = remove_cvref_t<R>;
			return delegate_awaiter<child_type>(std::move(nested.range));
		}

		template<class R, class A>
			requires ranges::input_range<R> &&
				 (!::cx::detail::is_generator<remove_cvref_t<R>>) &&
				 (convertible_to<ranges::range_reference_t<R>, yielded> ||
				  (is_rvalue_reference_v<yielded> &&
				   same_as<remove_cv_t<element_type>, value_type> &&
				   constructible_from<value_type, ranges::range_reference_t<R>>))
		auto yield_value(ranges::elements_of<R, A> nested)
		{
			// Store rvalues in the helper coroutine's parameter. Preserve
			// references for borrowed lvalues, including arrays.
			using storage = conditional_t<is_lvalue_reference_v<R>, R, remove_cvref_t<R>>;
			auto child = from_range<storage>(forward<R>(nested.range));
			return delegate_awaiter<generator>(std::move(child));
		}

		template<class T>
		void await_transform(T&&) = delete;
	};

	class iterator
	{
		handle_type handle_{};
		explicit iterator(handle_type h) noexcept : handle_(h) {}
		friend class generator;

	public:
		using iterator_concept = input_iterator_tag;
		using value_type = typename generator::value_type;
		using difference_type = ptrdiff_t;

		iterator() noexcept = default;
		iterator(const iterator&) = delete;
		iterator& operator=(const iterator&) = delete;
		iterator(iterator&& other) noexcept : handle_(exchange(other.handle_, {})) {}
		iterator& operator=(iterator&& other) noexcept
		{
			if (this != addressof(other))
				handle_ = exchange(other.handle_, {});
			return *this;
		}

		reference operator*() const
		{
			auto* value = static_cast<element_type*>(const_cast<void*>(handle_.promise().current));
			return static_cast<reference>(*value);
		}

		iterator& operator++()
		{
			auto& p = handle_.promise();
			p.active->self.resume();
			if (handle_.done())
				rethrow_error(addressof(p));
			return *this;
		}

		void operator++(int) { ++*this; }

		friend bool operator==(const iterator& it, default_sentinel_t) noexcept
		{
			return !it.handle_ || it.handle_.done();
		}
	};

	generator() noexcept = default;
	generator(const generator&) = delete;
	generator& operator=(const generator&) = delete;

	generator(generator&& other) noexcept
		: handle_(exchange(other.handle_, {})), started_(exchange(other.started_, false)) {}

	generator& operator=(generator&& other) noexcept
	{
		if (this != addressof(other))
		{
			if (handle_)
				handle_.destroy();
			handle_ = exchange(other.handle_, {});
			started_ = exchange(other.started_, false);
		}
		return *this;
	}

	~generator()
	{
		if (handle_)
			handle_.destroy();
	}

	iterator begin()
	{
		if (!handle_)
			return {};
		if (started_)
		{
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
			throw logic_error("generator::begin called more than once");
#else
			terminate();
#endif
		}
		started_ = true;
		handle_.resume();
		if (handle_.done())
			rethrow_error(addressof(handle_.promise()));
		return iterator(handle_);
	}

	default_sentinel_t end() const noexcept { return {}; }

private:
	explicit generator(handle_type h) noexcept : handle_(h) {}
	handle_type handle_{};
	bool started_ = false;
};
}
#endif

namespace cx {
using std::generator;
}
