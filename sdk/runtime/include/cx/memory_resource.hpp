// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/memory_resource.hpp requires the freestanding SDK; use <memory_resource> when hosted"
#endif
#ifndef _GLIBCXX_MEMORY_RESOURCE
#define _GLIBCXX_MEMORY_RESOURCE 1
#endif
#include "memory.hpp"
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <new>
#include <tuple>
#include <type_traits>
#include <utility>
namespace cx::detail::pmr{
[[noreturn]] inline void failure()noexcept{std::terminate();}
inline bool alignment_valid(std::size_t value)noexcept{return value && !(value&(value-1));}
inline std::size_t grow(std::size_t value)noexcept{
    const auto maximum=std::numeric_limits<std::size_t>::max();
    return value>maximum/2?maximum:value*2;
}
}
namespace std::pmr{
class memory_resource{
public:
    memory_resource()=default;
    memory_resource(const memory_resource&)=default;
    memory_resource& operator=(const memory_resource&)=default;
    virtual ~memory_resource()=default;
    void* allocate(size_t bytes,size_t alignment=alignof(max_align_t)){
        if(!cx::detail::pmr::alignment_valid(alignment))cx::detail::pmr::failure();
        void* result=do_allocate(bytes,alignment);
        if(!result)cx::detail::pmr::failure();
        return result;
    }
    void deallocate(void* pointer,size_t bytes,size_t alignment=alignof(max_align_t)){
        if(!cx::detail::pmr::alignment_valid(alignment))cx::detail::pmr::failure();
        do_deallocate(pointer,bytes,alignment);
    }
    bool is_equal(const memory_resource& other)const noexcept{return do_is_equal(other);}
private:
    virtual void* do_allocate(size_t,size_t)=0;
    virtual void do_deallocate(void*,size_t,size_t)=0;
    virtual bool do_is_equal(const memory_resource&)const noexcept=0;
};
inline bool operator==(const memory_resource& left,const memory_resource& right)noexcept{
    return std::addressof(left)==std::addressof(right) || left.is_equal(right);
}
inline bool operator!=(const memory_resource& left,const memory_resource& right)noexcept{return !(left==right);}
}
namespace cx::detail::pmr{
class new_delete final:public std::pmr::memory_resource{
    void* do_allocate(std::size_t bytes,std::size_t alignment)override{
        if(!bytes)bytes=1;
        if(alignment>__STDCPP_DEFAULT_NEW_ALIGNMENT__)return ::operator new(bytes,std::align_val_t(alignment));
        return ::operator new(bytes);
    }
    void do_deallocate(void* pointer,std::size_t,std::size_t alignment)override{
        if(alignment>__STDCPP_DEFAULT_NEW_ALIGNMENT__)::operator delete(pointer,std::align_val_t(alignment));
        else ::operator delete(pointer);
    }
    bool do_is_equal(const std::pmr::memory_resource& other)const noexcept override{return this==std::addressof(other);}
};
class null final:public std::pmr::memory_resource{
    void* do_allocate(std::size_t,std::size_t)override{failure();}
    void do_deallocate(void*,std::size_t,std::size_t)override{}
    bool do_is_equal(const std::pmr::memory_resource& other)const noexcept override{return this==std::addressof(other);}
};
}
namespace std::pmr{
inline memory_resource* new_delete_resource()noexcept{
    // The program-wide resource survives static teardown. Its one allocation
    // uses the native global allocator, never the default PMR resource.
    static auto* resource=new cx::detail::pmr::new_delete;return resource;
}
inline memory_resource* null_memory_resource()noexcept{
    static auto* resource=new cx::detail::pmr::null;return resource;
}
}
namespace cx::detail::pmr{
inline std::pmr::memory_resource*& default_slot()noexcept{
    static std::pmr::memory_resource* resource=std::pmr::new_delete_resource();return resource;
}
}
namespace std::pmr{
inline memory_resource* get_default_resource()noexcept{
    return __atomic_load_n(&cx::detail::pmr::default_slot(),__ATOMIC_ACQUIRE);
}
inline memory_resource* set_default_resource(memory_resource* resource)noexcept{
    if(!resource)resource=new_delete_resource();
    return __atomic_exchange_n(&cx::detail::pmr::default_slot(),resource,__ATOMIC_ACQ_REL);
}
template<class T=byte>class polymorphic_allocator{
    memory_resource* resource_;
    template<class U>static size_t bytes_for(size_t count){
        if(count>numeric_limits<size_t>::max()/sizeof(U))cx::detail::pmr::failure();
        return count*sizeof(U);
    }
public:
    static_assert(is_object_v<T> && !is_const_v<T> && !is_volatile_v<T>,
                  "polymorphic_allocator needs a cv-unqualified object type");
    using value_type=T;
    using size_type=size_t;
    using difference_type=ptrdiff_t;
    using propagate_on_container_copy_assignment=false_type;
    using propagate_on_container_move_assignment=false_type;
    using propagate_on_container_swap=false_type;
    using is_always_equal=false_type;
    template<class U>struct rebind{using other=polymorphic_allocator<U>;};
    polymorphic_allocator()noexcept:resource_(get_default_resource()){}
    polymorphic_allocator(memory_resource* resource)noexcept:resource_(resource){
        if(!resource_)cx::detail::pmr::failure();
    }
    polymorphic_allocator(const polymorphic_allocator&)noexcept=default;
    template<class U>polymorphic_allocator(const polymorphic_allocator<U>& other)noexcept:resource_(other.resource()){}
    polymorphic_allocator& operator=(const polymorphic_allocator&)=delete;
    T* allocate(size_t count){return static_cast<T*>(resource_->allocate(bytes_for<T>(count),alignof(T)));}
    void deallocate(T* pointer,size_t count){resource_->deallocate(pointer,bytes_for<T>(count),alignof(T));}
    void* allocate_bytes(size_t bytes,size_t alignment=alignof(max_align_t)){return resource_->allocate(bytes,alignment);}
    void deallocate_bytes(void* pointer,size_t bytes,size_t alignment=alignof(max_align_t)){resource_->deallocate(pointer,bytes,alignment);}
    template<class U>U* allocate_object(size_t count=1){
        return static_cast<U*>(allocate_bytes(bytes_for<U>(count),alignof(U)));
    }
    template<class U>void deallocate_object(U* pointer,size_t count=1){
        deallocate_bytes(pointer,bytes_for<U>(count),alignof(U));
    }
    template<class U,class... A>void construct(U* pointer,A&&... a){
        std::uninitialized_construct_using_allocator(pointer,*this,std::forward<A>(a)...);
    }
    template<class U>void destroy(U* pointer){std::destroy_at(pointer);}
    template<class U,class... A>U* new_object(A&&... a){
        U* pointer=allocate_object<U>();
        struct allocation_guard{
            polymorphic_allocator* owner;U* value;
            ~allocation_guard(){if(value)owner->template deallocate_object<U>(value);}
        } guard{this,pointer};
        construct(pointer,std::forward<A>(a)...);guard.value=nullptr;return pointer;
    }
    template<class U>void delete_object(U* pointer){destroy(pointer);deallocate_object(pointer);}
    polymorphic_allocator select_on_container_copy_construction()const noexcept{return polymorphic_allocator();}
    memory_resource* resource()const noexcept{return resource_;}
    size_t max_size()const noexcept{return numeric_limits<size_t>::max()/sizeof(T);}
};
template<class T,class U>bool operator==(const polymorphic_allocator<T>& left,const polymorphic_allocator<U>& right)noexcept{
    return *left.resource()==*right.resource();
}
template<class T,class U>bool operator!=(const polymorphic_allocator<T>& left,const polymorphic_allocator<U>& right)noexcept{return !(left==right);}
class monotonic_buffer_resource:public memory_resource{
    struct block{
        block* previous;
        size_t bytes;
        size_t alignment;
    };
    memory_resource* upstream_;
    void* initial_buffer_;
    size_t initial_size_;
    size_t initial_next_;
    unsigned char* cursor_;
    size_t remaining_;
    size_t next_;
    block* blocks_=nullptr;
    static memory_resource* require(memory_resource* resource){
        if(!resource)cx::detail::pmr::failure();return resource;
    }
    static size_t require_size(size_t size){if(!size)cx::detail::pmr::failure();return size;}
    void* take(size_t bytes,size_t alignment)noexcept{
        if(!cursor_)return nullptr;
        const auto address=reinterpret_cast<uintptr_t>(cursor_);
        const size_t padding=(alignment-(address&(alignment-1)))&(alignment-1);
        if(padding>remaining_ || bytes>remaining_-padding)return nullptr;
        auto* result=cursor_+padding;cursor_=result+bytes;remaining_-=padding+bytes;return result;
    }
protected:
    void* do_allocate(size_t bytes,size_t alignment)override{
        if(!bytes)bytes=1;
        if(void* result=take(bytes,alignment))return result;
        const auto payload=bytes>next_?bytes:next_;
        const auto maximum=numeric_limits<size_t>::max();
        if(payload>maximum-sizeof(block) || alignment-1>maximum-sizeof(block)-payload)cx::detail::pmr::failure();
        const size_t total=sizeof(block)+payload+alignment-1;
        const size_t upstream_alignment=alignment>alignof(block)?alignment:alignof(block);
        void* memory=upstream_->allocate(total,upstream_alignment);
        blocks_=std::construct_at(static_cast<block*>(memory),block{blocks_,total,upstream_alignment});
        cursor_=static_cast<unsigned char*>(memory)+sizeof(block);remaining_=total-sizeof(block);
        next_=cx::detail::pmr::grow(payload);
        void* result=take(bytes,alignment);if(!result)cx::detail::pmr::failure();return result;
    }
    void do_deallocate(void*,size_t,size_t)override{}
    bool do_is_equal(const memory_resource& other)const noexcept override{return this==std::addressof(other);}
public:
    explicit monotonic_buffer_resource(memory_resource* upstream)
        :upstream_(require(upstream)),initial_buffer_(nullptr),initial_size_(0),initial_next_(1024),
         cursor_(nullptr),remaining_(0),next_(initial_next_){}
    monotonic_buffer_resource(size_t initial_size,memory_resource* upstream)
        :upstream_(require(upstream)),initial_buffer_(nullptr),initial_size_(0),initial_next_(require_size(initial_size)),
         cursor_(nullptr),remaining_(0),next_(initial_next_){}
    monotonic_buffer_resource(void* buffer,size_t size,memory_resource* upstream)
        :upstream_(require(upstream)),initial_buffer_(buffer),initial_size_(size),
         initial_next_(cx::detail::pmr::grow(size?size:1)),cursor_(static_cast<unsigned char*>(buffer)),
         remaining_(size),next_(initial_next_){
        if(!buffer && size)cx::detail::pmr::failure();
    }
    monotonic_buffer_resource():monotonic_buffer_resource(get_default_resource()){}
    explicit monotonic_buffer_resource(size_t initial_size):monotonic_buffer_resource(initial_size,get_default_resource()){}
    monotonic_buffer_resource(void* buffer,size_t size):monotonic_buffer_resource(buffer,size,get_default_resource()){}
    monotonic_buffer_resource(const monotonic_buffer_resource&)=delete;
    monotonic_buffer_resource& operator=(const monotonic_buffer_resource&)=delete;
    ~monotonic_buffer_resource()override{release();}
    void release(){
        while(blocks_){
            auto* current=blocks_;blocks_=current->previous;
            const auto bytes=current->bytes,alignment=current->alignment;
            std::destroy_at(current);upstream_->deallocate(current,bytes,alignment);
        }
        cursor_=static_cast<unsigned char*>(initial_buffer_);remaining_=initial_size_;next_=initial_next_;
    }
    memory_resource* upstream_resource()const noexcept{return upstream_;}
};
}
#undef __cpp_lib_memory_resource
#define __cpp_lib_memory_resource 201603L
#undef __cpp_lib_polymorphic_allocator
#define __cpp_lib_polymorphic_allocator 201902L

#include "pmr_pool.hpp"
