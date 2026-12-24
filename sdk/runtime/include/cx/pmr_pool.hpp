// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/pmr_pool.hpp requires the freestanding SDK; use <memory_resource> when hosted"
#endif
#include "memory_resource.hpp"
#include "mutex.hpp"
namespace std::pmr{
struct pool_options{
    size_t max_blocks_per_chunk=0;
    size_t largest_required_pool_block=0;
};
}
namespace cx::detail::pmr{
class pool_storage{
    static constexpr std::size_t pooled_alignment=alignof(std::max_align_t);
    static constexpr std::size_t block_limit=4096;
    static constexpr std::size_t chunk_block_limit=64;
    struct free_node{free_node* next;};
    struct chunk{chunk* next;std::size_t bytes,alignment;};
    struct bucket{
        bucket* next;
        std::size_t stride,next_count;
        free_node* free;
        chunk* chunks;
    };
    struct direct{
        direct* previous;
        direct* next;
        void* returned;
        std::size_t bytes,alignment;
    };
    std::pmr::memory_resource* upstream_;
    std::pmr::pool_options options_;
    bucket* pools_=nullptr;
    direct* direct_=nullptr;
    static constexpr std::size_t minimum_stride=
        pooled_alignment>sizeof(free_node)?pooled_alignment:sizeof(free_node);
    static std::size_t round_block(std::size_t bytes)noexcept{
        std::size_t stride=1;
        while(stride<minimum_stride || stride<bytes)stride*=2;
        return stride;
    }
    static std::pmr::pool_options normalized(std::pmr::pool_options options)noexcept{
        if(!options.max_blocks_per_chunk || options.max_blocks_per_chunk>chunk_block_limit)
            options.max_blocks_per_chunk=chunk_block_limit;
        if(!options.largest_required_pool_block || options.largest_required_pool_block>block_limit)
            options.largest_required_pool_block=block_limit;
        else options.largest_required_pool_block=round_block(options.largest_required_pool_block);
        return options;
    }
    std::size_t class_for(std::size_t bytes,std::size_t alignment)const noexcept{
        if(alignment>pooled_alignment || bytes>options_.largest_required_pool_block)return 0;
        return round_block(bytes?bytes:1);
    }
    bucket* find(std::size_t stride)const noexcept{
        for(auto* item=pools_;item;item=item->next)if(item->stride==stride)return item;
        return nullptr;
    }
    bucket& obtain(std::size_t stride){
        if(auto* item=find(stride))return *item;
        void* memory=upstream_->allocate(sizeof(bucket),alignof(bucket));
        auto* item=std::construct_at(static_cast<bucket*>(memory),bucket{pools_,stride,1,nullptr,nullptr});
        pools_=item;return *item;
    }
    void replenish(bucket& pool){
        const auto count=pool.next_count;
        const auto prefix=(sizeof(chunk)+pooled_alignment-1)&~(pooled_alignment-1);
        const auto maximum=std::numeric_limits<std::size_t>::max();
        if(pool.stride>(maximum-prefix)/count)failure();
        const auto bytes=prefix+pool.stride*count;
        void* memory=upstream_->allocate(bytes,pooled_alignment);
        auto* owned=std::construct_at(static_cast<chunk*>(memory),chunk{pool.chunks,bytes,pooled_alignment});
        auto* payload=static_cast<unsigned char*>(memory)+prefix;
        for(std::size_t i=0;i<count;++i){
            auto* node=std::construct_at(reinterpret_cast<free_node*>(payload+i*pool.stride),free_node{pool.free});
            pool.free=node;
        }
        pool.chunks=owned;
        pool.next_count=count>options_.max_blocks_per_chunk/2?options_.max_blocks_per_chunk:count*2;
    }
    void* allocate_direct(std::size_t bytes,std::size_t alignment){
        if(!bytes)bytes=1;
        const auto maximum=std::numeric_limits<std::size_t>::max();
        if(bytes>maximum-sizeof(direct) || alignment-1>maximum-sizeof(direct)-bytes)failure();
        const auto total=sizeof(direct)+bytes+alignment-1;
        const auto raw_alignment=alignment>alignof(direct)?alignment:alignof(direct);
        void* memory=upstream_->allocate(total,raw_alignment);
        auto* data=static_cast<unsigned char*>(memory)+sizeof(direct);
        const auto address=reinterpret_cast<std::uintptr_t>(data);
        const auto padding=(alignment-(address&(alignment-1)))&(alignment-1);
        void* returned=data+padding;
        auto* item=std::construct_at(static_cast<direct*>(memory),direct{nullptr,direct_,returned,total,raw_alignment});
        if(direct_)direct_->previous=item;
        direct_=item;return returned;
    }
    void deallocate_direct(void* pointer){
        auto* item=direct_;
        while(item && item->returned!=pointer)item=item->next;
        if(!item)failure();
        if(item->previous)item->previous->next=item->next;else direct_=item->next;
        if(item->next)item->next->previous=item->previous;
        const auto bytes=item->bytes,alignment=item->alignment;
        std::destroy_at(item);upstream_->deallocate(item,bytes,alignment);
    }
public:
    pool_storage(const std::pmr::pool_options& options,std::pmr::memory_resource* upstream)
        :upstream_(upstream),options_(normalized(options)){if(!upstream_)failure();}
    pool_storage(const pool_storage&)=delete;
    pool_storage& operator=(const pool_storage&)=delete;
    void* allocate(std::size_t bytes,std::size_t alignment){
        const auto stride=class_for(bytes,alignment);
        if(!stride)return allocate_direct(bytes,alignment);
        auto& pool=obtain(stride);
        if(!pool.free)replenish(pool);
        auto* result=pool.free;pool.free=result->next;std::destroy_at(result);return result;
    }
    void deallocate(void* pointer,std::size_t bytes,std::size_t alignment){
        const auto stride=class_for(bytes,alignment);
        if(!stride){deallocate_direct(pointer);return;}
        auto* pool=find(stride);
        if(!pool || !pointer)failure();
        pool->free=std::construct_at(static_cast<free_node*>(pointer),free_node{pool->free});
    }
    void release(){
        while(direct_){
            auto* item=direct_;direct_=item->next;
            const auto bytes=item->bytes,alignment=item->alignment;
            std::destroy_at(item);upstream_->deallocate(item,bytes,alignment);
        }
        while(pools_){
            auto* pool=pools_;pools_=pool->next;
            while(pool->chunks){
                auto* item=pool->chunks;pool->chunks=item->next;
                const auto bytes=item->bytes,alignment=item->alignment;
                std::destroy_at(item);upstream_->deallocate(item,bytes,alignment);
            }
            std::destroy_at(pool);upstream_->deallocate(pool,sizeof(bucket),alignof(bucket));
        }
    }
    std::pmr::memory_resource* upstream_resource()const noexcept{return upstream_;}
    std::pmr::pool_options options()const noexcept{return options_;}
};
}
namespace std::pmr{
class unsynchronized_pool_resource:public memory_resource{
    cx::detail::pmr::pool_storage storage_;
protected:
    void* do_allocate(size_t bytes,size_t alignment)override{return storage_.allocate(bytes,alignment);}
    void do_deallocate(void* pointer,size_t bytes,size_t alignment)override{storage_.deallocate(pointer,bytes,alignment);}
    bool do_is_equal(const memory_resource& other)const noexcept override{return this==std::addressof(other);}
public:
    unsynchronized_pool_resource(const pool_options& options,memory_resource* upstream):storage_(options,upstream){}
    unsynchronized_pool_resource():unsynchronized_pool_resource(pool_options{},get_default_resource()){}
    explicit unsynchronized_pool_resource(memory_resource* upstream):unsynchronized_pool_resource(pool_options{},upstream){}
    explicit unsynchronized_pool_resource(const pool_options& options):unsynchronized_pool_resource(options,get_default_resource()){}
    unsynchronized_pool_resource(const unsynchronized_pool_resource&)=delete;
    unsynchronized_pool_resource& operator=(const unsynchronized_pool_resource&)=delete;
    ~unsynchronized_pool_resource()override{release();}
    void release(){storage_.release();}
    memory_resource* upstream_resource()const noexcept{return storage_.upstream_resource();}
    pool_options options()const noexcept{return storage_.options();}
};
class synchronized_pool_resource:public memory_resource{
    mutable mutex gate_;
    cx::detail::pmr::pool_storage storage_;
protected:
    void* do_allocate(size_t bytes,size_t alignment)override{
        lock_guard lock(gate_);return storage_.allocate(bytes,alignment);
    }
    void do_deallocate(void* pointer,size_t bytes,size_t alignment)override{
        lock_guard lock(gate_);storage_.deallocate(pointer,bytes,alignment);
    }
    bool do_is_equal(const memory_resource& other)const noexcept override{return this==std::addressof(other);}
public:
    synchronized_pool_resource(const pool_options& options,memory_resource* upstream):storage_(options,upstream){}
    synchronized_pool_resource():synchronized_pool_resource(pool_options{},get_default_resource()){}
    explicit synchronized_pool_resource(memory_resource* upstream):synchronized_pool_resource(pool_options{},upstream){}
    explicit synchronized_pool_resource(const pool_options& options):synchronized_pool_resource(options,get_default_resource()){}
    synchronized_pool_resource(const synchronized_pool_resource&)=delete;
    synchronized_pool_resource& operator=(const synchronized_pool_resource&)=delete;
    ~synchronized_pool_resource()override{release();}
    void release(){lock_guard lock(gate_);storage_.release();}
    memory_resource* upstream_resource()const noexcept{return storage_.upstream_resource();}
    pool_options options()const noexcept{return storage_.options();}
};
}
