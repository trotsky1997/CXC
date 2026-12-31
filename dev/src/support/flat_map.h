#pragma once

#include <cstddef>
#include <cstdint>
#include "counted_array.h"
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// An open-addressed map from a small trivially copyable key (compact
// identities: interned pointers, counts) to a value, its slots in one
// array at most half full that doubles as it grows: an insertion
// allocates nothing but that growth. Each slot keeps its key's hash, so a
// probe compares keys only on a hash match. Entries are never removed one
// by one (clear() drops them all).
// Production uses TrackWork=false, so no probe/rehash counter work
// or nonempty instrumentation state exists on the default path.
struct FlatMapNoWork {};
struct FlatMapWork
{
    size_t probes=0, growths=0, rehashed=0, inserted=0;
};
template<typename Key, typename Value, typename Hash, bool TrackWork=false>
class FlatMap
{
	static_assert(std::is_trivially_copyable<Key>::value && std::is_trivially_copyable<Value>::value,
		"flat map slots copy bitwise");

public:
	FlatMap() : max_slots_(cxc::support::CountedArray<Slot>::maximum_count()) {}
	explicit FlatMap(size_t maximum_slots) : max_slots_(maximum_slots)
	{
		if (maximum_slots > cxc::support::CountedArray<Slot>::maximum_count())
			throw std::length_error("flat map slot extent");
	}
	FlatMap(const FlatMap&)=delete;
	FlatMap& operator=(const FlatMap&)=delete;
	FlatMap(FlatMap&& other) noexcept : FlatMap() { swap(other); }
	FlatMap& operator=(FlatMap&& other) noexcept
	{
		if(this!=&other){FlatMap moved(std::move(other));swap(moved);}
		return *this;
	}

	// The value of `key`, or null when absent.
	Value* find(const Key& key)
	{
		if (capacity_ == 0)
			return nullptr;
		const size_t position = position_of(key, hash_of(key));
		return full_[position] ? &slots_[position].value : nullptr;
	}

	// Inserts `key`, which is absent.
	void insert(const Key& key, const Value& value)
	{
		const uint32_t hash = hash_of(key);
		// Preserve actual input values even if they borrow an old slot
		// that a subsequent successful growth invalidates.
		const Slot staged{key,value,hash};
		size_t position=0;
		if(capacity_){
			position=position_of(key,hash);
			if(full_[position])throw std::logic_error("flat map duplicate insertion");
		}
		if(count_ >= capacity_/2){
			grow();
			// The equality check already proved absence before growth.
			// Rehash plus insertion touches only actual slots and cached
			// digests, with no further user comparison.
			position=empty_position(full_,capacity_,hash);
		}
		slots_[position] = staged;
		full_[position] = 1;
		++count_;
		if constexpr(TrackWork)tick(work_.inserted);
	}

    // Const bounded inspection of actual occupied slots. No lookup,
    // mutation, rehash or count changes; incomplete scans return false.
    template<class Visitor>
    bool visit_bounded(size_t slot_limit,Visitor&& visit) const {
        if(capacity_>slot_limit)return false;
        size_t seen=0;
        for(size_t i=0;i<capacity_;++i)if(full_[i]) {
            ++seen;
            if(!visit(slots_[i].key,slots_[i].value))return false;
        }
        return seen==count_;
    }

	size_t size() const { return count_; }
	size_t capacity() const noexcept {return capacity_;}
	const auto& work() const noexcept {return work_;}

	void swap(FlatMap& other)
	{
		slots_.swap(other.slots_);
		full_.swap(other.full_);
		// Actual selected utility has no general std::swap; these
		// exact scalar/optional aggregate fields have nonthrowing copies.
		size_t temporary=capacity_;capacity_=other.capacity_;other.capacity_=temporary;
		temporary=count_;count_=other.count_;other.count_=temporary;
		temporary=max_slots_;max_slots_=other.max_slots_;other.max_slots_=temporary;
		if constexpr(TrackWork){
			const FlatMapWork previous=work_;work_=other.work_;other.work_=previous;
		}
	}

	// Removes every entry, keeping the slots for the next ones (an owner
	// whose entries die together).
	void clear()
	{
		if (count_ == 0)
			return;
		full_.assign(capacity_, 0);
		count_ = 0;
	}

	// clear() for an owner reused across inputs of different sizes: slots
	// far beyond what `expected` entries need are released rather than
	// cleared, so a large input does not make every later clear() cost its
	// size.
	void clear(size_t expected)
	{
		if (capacity_ > 64 && expected < capacity_ / 8)
		{
			slots_.reset();
			std::vector<uint8_t>().swap(full_);
			capacity_ = 0;
			count_ = 0;
			return;
		}
		clear();
	}

private:
	// A slot's contents mean something only where full_ is set (slots are
	// never initialized as a whole: clearing resets the flags alone).
	struct Slot
	{
		Key key;
		Value value;
		uint32_t hash;
	};

	static uint32_t hash_of(const Key& key)
	{
		uint64_t bits = static_cast<uint64_t>(Hash()(key));
		bits ^= bits >> 33;
		bits *= 0xff51afd7ed558ccdull;
		bits ^= bits >> 33;
		return static_cast<uint32_t>(bits);
	}

	// The slot holding `key`, or the empty slot where it would go.
	size_t position_of(const Key& key, uint32_t hash) const
	{
		const size_t mask = capacity_ - 1;
		size_t position = hash & mask;
		for(size_t visited=0;visited<capacity_;++visited){
			if constexpr(TrackWork)tick(work_.probes);
			if(!full_[position] || (slots_[position].hash==hash && slots_[position].key==key))return position;
			position=(position+1)&mask;
		}
		__builtin_trap(); // half occupancy makes this unreachable
	}

	static void tick(size_t& value) noexcept {
		if(value!=static_cast<size_t>(-1))++value;
	}
	size_t empty_position(const std::vector<uint8_t>& flags,size_t capacity,uint32_t hash) const noexcept
	{
		const size_t mask=capacity-1;
		size_t position=hash&mask;
		for(size_t visited=0;visited<capacity;++visited){
			if constexpr(TrackWork)tick(work_.probes);
			if(!flags[position])return position;
			position=(position+1)&mask;
		}
		__builtin_trap();
	}

	void grow()
	{
		if(capacity_ && capacity_>max_slots_/2)throw std::length_error("flat map slot extent");
		const size_t next_capacity=capacity_?capacity_*2:64;
		if(next_capacity>max_slots_)throw std::length_error("flat map slot extent");
		// Both new allocations and array construction precede publication.
		// Old slot/flag ownership remains live on allocation or constructor
		// failure. Only occupied slots are copied; no whole-slot zero fill.
		cxc::support::CountedArray<Slot> next_slots(next_capacity);
		std::vector<uint8_t> next_full(next_capacity,static_cast<uint8_t>(0));
		for(size_t k=0;k<capacity_;++k){
			if(!full_[k])continue;
			const size_t position=empty_position(next_full,next_capacity,slots_[k].hash);
			next_slots[position]=slots_[k];
			next_full[position]=1;
			if constexpr(TrackWork)tick(work_.rehashed);
		}
		slots_.swap(next_slots);
		full_.swap(next_full);
		capacity_=next_capacity;
		if constexpr(TrackWork)tick(work_.growths);
	}

	cxc::support::CountedArray<Slot> slots_;
	std::vector<uint8_t> full_; // per slot: holds an entry
	size_t capacity_=0;
	size_t count_=0;
	size_t max_slots_;
	[[no_unique_address]] mutable std::conditional_t<TrackWork,FlatMapWork,FlatMapNoWork> work_{};

};
