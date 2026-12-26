#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>

// A bump allocator for objects that live as long as their owner, such as a
// translation unit's interned identifiers, macro definitions and produced
// token spellings. Memory is taken from geometrically growing blocks and
// released in bulk when the arena is destroyed; objects are never destroyed
// individually, so only trivially destructible types are allocated.
class Arena
{
public:
	Arena() : head_(nullptr), next_(nullptr), limit_(nullptr), bytes_reserved_(0) {}
	~Arena();

	Arena(const Arena&) = delete;
	Arena& operator=(const Arena&) = delete;

	void* allocate(std::size_t size, std::size_t alignment)
	{
		if (alignment == 0 || (alignment & (alignment - 1)) != 0 ||
			alignment > maximum_extent || size > maximum_extent)
			throw std::bad_alloc{};
		if (next_ != nullptr)
		{
			const uintptr_t current = reinterpret_cast<uintptr_t>(next_);
			const uintptr_t end = reinterpret_cast<uintptr_t>(limit_);
			const uintptr_t residual = current & (alignment - 1);
			const uintptr_t pad = residual == 0 ? 0 : alignment - residual;
			if (current <= end && pad <= end - current && size <= end - current - pad)
			{
				const uintptr_t start = current + pad;
				next_ = reinterpret_cast<char*>(start + size);
				return reinterpret_cast<void*>(start);
			}
		}
		return allocate_slow(size, alignment);
	}

	// Default-initialized storage for `count` objects of a trivially
	// destructible type.
	template<typename T>
	T* allocate_array(std::size_t count)
	{
		static_assert(std::is_trivially_destructible<T>::value, "arena objects are not destroyed");
		const std::size_t actual_count = count == 0 ? 1 : count;
		if (actual_count > maximum_extent / sizeof(T))
			throw std::bad_array_new_length{};
		// On a real constructor failure, drop only this allocation and any
		// newly obtained blocks. Trivial destruction is required above.
		struct Pending
		{
			Arena& owner;
			Mark before;
			bool active;
			~Pending() noexcept { if (active) owner.rewind(before); }
		};
		Pending pending{ *this, mark(), true };
		void* storage = allocate(sizeof(T) * actual_count, alignof(T));
		T* result = new (storage) T[actual_count];
		pending.active = false;
		return result;
	}

	template<typename T>
	T* copy_array(const T* source, std::size_t count)
	{
		static_assert(std::is_trivially_copyable<T>::value, "arena copies are bitwise");
		const std::size_t actual_count = count == 0 ? 1 : count;
		if (actual_count > maximum_extent / sizeof(T))
			throw std::bad_array_new_length{};
		T* target = static_cast<T*>(allocate(sizeof(T) * actual_count, alignof(T)));
		if (count != 0)
			std::memcpy(target, source, sizeof(T) * count);
		return target;
	}

	// A copy of `length` bytes followed by a null byte.
	const char* copy_string(const char* text, std::size_t length)
	{
		if (length >= maximum_extent)
			throw std::bad_array_new_length{};
		char* target = static_cast<char*>(allocate(length + 1, 1));
		if (length != 0)
			std::memcpy(target, text, length);
		target[length] = '\0';
		return target;
	}

	// Bytes obtained from the system so far (telemetry).
	std::size_t bytes_reserved() const { return bytes_reserved_; }

private:
	struct Block
	{
		Block* next;
		std::size_t size;
	};

public:
	// A position in the arena. rewind() releases everything allocated
	// after mark() in bulk, so a parser checkpoint drops the nodes of an
	// abandoned alternative. Nothing allocated after the mark may be
	// referenced once the arena is rewound.
	struct Mark
	{
		Block* head;
		char* next;
		char* limit;
	};

	Mark mark() const { return Mark{ head_, next_, limit_ }; }
	void rewind(const Mark& mark) noexcept;

private:
	static constexpr std::size_t maximum_extent =
		static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max());
	[[gnu::cold]] void* allocate_slow(std::size_t size, std::size_t alignment);

	Block* head_;
	char* next_;
	char* limit_;
	std::size_t bytes_reserved_;
};
