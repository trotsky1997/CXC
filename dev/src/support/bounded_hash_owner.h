// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <stdexcept>
#include <utility>
#if __STDC_HOSTED__
#include <new>
#else
#include <cx/inline_object_slot.hpp>
#endif

namespace cxc::support {

// Private compiler association owner, not a standard-container facade.
// Native Linux-x64 and hosted maintenance use the same ownership algorithm.
// Keys are never exposed mutably; returned value pointers are scoped borrows,
// stable across insertion/reserve, invalidated by clear/destruction.
struct HashUnit {};
template<class Key, class Value, class Hash=std::hash<Key>, class Equal=std::equal_to<Key>>
class BoundedHashOwner {
    struct Node {
        const Key key;
        Value value;
        std::size_t digest;
        Node(const Key& k,std::size_t h):key(k),value(),digest(h){}
    };
    static_assert(alignof(Node)<=16,"bounded hash owner requires alignment <=16");
    static_assert(noexcept(std::declval<Key&>().~Key()) &&
                  noexcept(std::declval<Value&>().~Value()),"bounded hash owner requires nonthrowing destruction");
public:
    static constexpr std::size_t maximum_entries=1048576;
    struct Work {
        std::size_t probes=0,rehashes=0,rehash_nodes=0,insertions=0,duplicates=0;
        std::size_t node_allocations=0,node_releases=0,bucket_allocations=0,bucket_releases=0;
    };
    struct InsertResult { Value* value; bool inserted; };
private:
    Node** buckets_=nullptr;
    std::size_t buckets_count_=0,size_=0,limit_;
    mutable Work work_{};
    // Counters record real work, saturating rather than wrapping after
    // an arbitrarily long-lived collection.
    static void tick(std::size_t& n) noexcept {
        if(n!=static_cast<std::size_t>(-1))++n;
    }
    static std::size_t initial_index(std::size_t digest,std::size_t count) noexcept {
        // Fold upper bits before applying the power-of-two mask. Full
        // digest and equality still determine identity, never the slot.
        digest^=digest>>(sizeof(std::size_t)*4);
        return digest&(count-1);
    }
    Node* lookup(const Key& key,std::size_t digest) const {
        if(!buckets_count_)return nullptr;
        std::size_t index=initial_index(digest,buckets_count_);
        for(std::size_t checked=0;checked<buckets_count_;++checked) {
            tick(work_.probes);
            Node* node=buckets_[index];
            if(!node)return nullptr;
            if(node->digest==digest&&Equal{}(node->key,key))return node;
            index=(index+1)&(buckets_count_-1);
        }
        return nullptr;
    }
    void publish(Node** table,std::size_t count,Node* node) noexcept {
        std::size_t index=initial_index(node->digest,count);
        for(std::size_t checked=0;checked<count;++checked) {
            tick(work_.probes);
            if(!table[index]){table[index]=node;return;}
            index=(index+1)&(count-1);
        }
        // Half-load invariant: a complete probe cycle cannot be full.
        __builtin_trap();
    }
    void release_node(Node* n) noexcept {
        n->~Node();std::free(n);tick(work_.node_releases);
    }
    void release_buckets() noexcept {
        if(buckets_){std::free(buckets_);tick(work_.bucket_releases);}
        buckets_=nullptr;buckets_count_=0;
    }
    struct Pending {
        BoundedHashOwner& owner;
        void* raw;
        Node* node=nullptr;
        ~Pending() noexcept {
            if(!raw)return;
            if(node)owner.release_node(node);
            else{std::free(raw);tick(owner.work_.node_releases);}
        }
    };
    static Node* construct(void* raw,const Key& key,std::size_t digest) {
#if __STDC_HOSTED__
        return ::new(raw) Node(key,digest);
#else
        return ::new (cx::rt::inline_slot_detail::placement_address{raw}) Node(key,digest);
#endif
    }
public:
    explicit BoundedHashOwner(std::size_t limit=maximum_entries):limit_(limit) {
        if(limit>maximum_entries)throw std::length_error("bounded hash entry limit");
    }
    ~BoundedHashOwner() noexcept {clear();release_buckets();}
    BoundedHashOwner(const BoundedHashOwner&)=delete;
    BoundedHashOwner& operator=(const BoundedHashOwner&)=delete;
    BoundedHashOwner(BoundedHashOwner&& other) noexcept
        :buckets_(other.buckets_),buckets_count_(other.buckets_count_),size_(other.size_),
         limit_(other.limit_),work_(other.work_) {
        other.buckets_=nullptr;other.buckets_count_=0;other.size_=0;other.work_=Work{};
    }
    BoundedHashOwner& operator=(BoundedHashOwner&& other) noexcept {
        if(this==&other)return *this;
        clear();release_buckets();
        buckets_=other.buckets_;buckets_count_=other.buckets_count_;size_=other.size_;
        limit_=other.limit_;work_=other.work_;
        other.buckets_=nullptr;other.buckets_count_=0;other.size_=0;other.work_=Work{};
        return *this;
    }
    std::size_t size() const noexcept {return size_;}
    std::size_t capacity() const noexcept {return buckets_count_/2;}
    std::size_t bucket_count() const noexcept {return buckets_count_;}
    std::size_t limit() const noexcept {return limit_;}
    const Work& work() const noexcept {return work_;}
    Value* find(const Key& key) {
        Node* n=lookup(key,Hash{}(key));return n?&n->value:nullptr;
    }
    const Value* find(const Key& key) const {
        Node* n=lookup(key,Hash{}(key));return n?&n->value:nullptr;
    }
    void reserve(std::size_t requested) {
        if(requested>limit_)throw std::length_error("bounded hash entry limit");
        if(requested<=capacity())return;
        // Proven bound: requested<=maximum_entries; power-of-two
        // count<=2*maximum_entries, multiplication provably representable
        // on the selected LP64 ABI (also checked explicitly).
        std::size_t count=buckets_count_?buckets_count_:8;
        while(count/2<requested)count*=2;
        if(count>static_cast<std::size_t>(-1)/sizeof(Node*))throw std::length_error("bounded hash extent");
        Node** next=static_cast<Node**>(std::malloc(count*sizeof(Node*)));
        if(!next)throw std::bad_alloc{};
        tick(work_.bucket_allocations);
        for(std::size_t i=0;i<count;++i)next[i]=nullptr;
        // Only pointer slots move; no key, value or lifetime changes,
        // and hashing/equality cannot throw after allocation succeeds.
        for(std::size_t i=0;i<buckets_count_;++i)
            if(buckets_[i]){publish(next,count,buckets_[i]);tick(work_.rehash_nodes);}
        release_buckets();
        buckets_=next;buckets_count_=count;tick(work_.rehashes);
    }
    InsertResult get_or_insert(const Key& key) {
        const std::size_t digest=Hash{}(key);
        if(Node* n=lookup(key,digest)){tick(work_.duplicates);return {&n->value,false};}
        if(size_==limit_)throw std::length_error("bounded hash entry limit");
        // Construct separately before growing. Any key/value constructor
        // or allocation exception frees the new raw/live node and leaves
        // the previously published collection (including capacity) intact.
        void* raw=std::malloc(sizeof(Node));
        if(!raw)throw std::bad_alloc{};
        tick(work_.node_allocations);
        Pending staged{*this,raw};
        staged.node=construct(raw,key,digest);
        reserve(size_+1);
        publish(buckets_,buckets_count_,staged.node);
        ++size_;tick(work_.insertions);
        Value* value=&staged.node->value;
        staged.raw=nullptr;
        return {value,true};
    }
    void clear() noexcept {
        for(std::size_t i=0;i<buckets_count_;++i)
            if(buckets_[i]){release_node(buckets_[i]);buckets_[i]=nullptr;}
        size_=0;
    }
};
} // namespace cxc::support
