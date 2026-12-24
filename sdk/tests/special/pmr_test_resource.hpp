// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <memory_resource>
#include <cstddef>
#include <cstdint>
#include <exception>
struct PmrCountingResource:std::pmr::memory_resource{
    struct Record{void* pointer;std::size_t bytes,alignment;};
    Record records[64]{};
    std::size_t live=0,allocations=0,deallocations=0,last_bytes=0,last_alignment=0;
    bool matched=true;
private:
    void* do_allocate(std::size_t bytes,std::size_t alignment)override{
        if(live==64)std::terminate();
        void* pointer=std::pmr::new_delete_resource()->allocate(bytes,alignment);
        records[live++]={pointer,bytes,alignment};++allocations;last_bytes=bytes;last_alignment=alignment;return pointer;
    }
    void do_deallocate(void* pointer,std::size_t bytes,std::size_t alignment)override{
        std::size_t index=0;while(index<live && records[index].pointer!=pointer)++index;
        if(index==live){matched=false;return;}
        if(records[index].bytes!=bytes || records[index].alignment!=alignment)matched=false;
        records[index]=records[--live];++deallocations;
        std::pmr::new_delete_resource()->deallocate(pointer,bytes,alignment);
    }
    bool do_is_equal(const std::pmr::memory_resource& other)const noexcept override{return this==&other;}
};
struct PmrDefaultGuard{
    std::pmr::memory_resource* old;
    explicit PmrDefaultGuard(std::pmr::memory_resource* resource):old(std::pmr::set_default_resource(resource)){}
    ~PmrDefaultGuard(){std::pmr::set_default_resource(old);}
};
inline bool pmr_aligned(const void* pointer,std::size_t alignment){
    return (reinterpret_cast<std::uintptr_t>(pointer)&(alignment-1))==0;
}
