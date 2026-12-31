// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace cxc::support {
// Examine a value-initialized actual scalar field, not aggregate padding
// or an assumed null-pointer representation. Slot types explicitly list
// every field, including nested scalar fields, in their zero proof.
template<class T>
bool zeroed_slot_field(const T& value) noexcept {
    static_assert(std::is_integral<T>::value||std::is_enum<T>::value||std::is_pointer<T>::value);
    const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
    for(std::size_t i=0;i<sizeof(T);++i)
        if(bytes[i]!=0)return false;
    return true;
}

// Fixed-count private hash-slot owner, not a vector allocator or a
// general container. Only explicitly opted-in trivial implicit-lifetime
// slot shapes use the actual calloc zero representation. C++20 calloc
// starts the lifetime of suitable implicit-lifetime objects; no
// nontrivial construct/destroy operations are skipped.
template<class T>
class ZeroedSlots {
    static_assert(std::is_trivial<T>::value&&std::is_trivially_copyable<T>::value&&
        std::is_trivially_destructible<T>::value);
    static_assert(alignof(T)<=alignof(std::max_align_t));
    T* data_=nullptr;
    std::size_t count_=0;
    static constexpr std::size_t max_count_=static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max())/sizeof(T);
    void reset() noexcept {
        if(data_)std::free(data_);
        data_=nullptr;count_=0;
    }
public:
    explicit ZeroedSlots(std::size_t count) {
        if(count>max_count_)throw std::bad_alloc();
        if(!count)return;
        if(!T::zeroed_representation())throw std::logic_error("nonzero hash slot representation");
        void* storage=std::calloc(count,sizeof(T));
        if(!storage)throw std::bad_alloc();
        if(reinterpret_cast<std::uintptr_t>(storage)%alignof(T)!=0) {
            std::free(storage);throw std::bad_alloc();
        }
        data_=static_cast<T*>(storage);count_=count;
    }
    ~ZeroedSlots(){reset();}
    ZeroedSlots(const ZeroedSlots&)=delete;
    ZeroedSlots& operator=(const ZeroedSlots&)=delete;
    ZeroedSlots(ZeroedSlots&& other) noexcept:data_(other.data_),count_(other.count_) {
        other.data_=nullptr;other.count_=0;
    }
    ZeroedSlots& operator=(ZeroedSlots&& other) noexcept {
        if(this!=&other) {
            reset();data_=other.data_;count_=other.count_;
            other.data_=nullptr;other.count_=0;
        }
        return *this;
    }
    std::size_t size() const noexcept {return count_;}
    std::size_t doubled_size() const {
        if(count_>max_count_/2)throw std::bad_alloc();
        return count_*2;
    }
    void swap(ZeroedSlots& other) noexcept {
        T* data=data_;data_=other.data_;other.data_=data;
        const auto count=count_;count_=other.count_;other.count_=count;
    }
    T& operator[](std::size_t index) {
        if(index>=count_)throw std::out_of_range("zeroed hash slot index");
        return data_[index];
    }
    const T& operator[](std::size_t index) const {
        if(index>=count_)throw std::out_of_range("zeroed hash slot index");
        return data_[index];
    }
    T* begin() noexcept{return data_;}
    const T* begin() const noexcept{return data_;}
    T* end() noexcept{return count_?data_+count_:data_;}
    const T* end() const noexcept{return count_?data_+count_:data_;}
};
} // namespace cxc::support
