// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifdef CX_NATIVE_SELECTED_UNORDERED
#include "linked_container.hpp"
#include <functional>
#include <initializer_list>
#include <stdexcept>
#else
#include "memory.hpp"
#include "ranges.hpp"
#include "text_hash.hpp"
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>
#endif
namespace cx::detail::unordered{
template<class Key,class Value,class KeyOf,class Hash,class Equal,class Allocator,bool Mutable>class table{
#ifdef CX_NATIVE_SELECTED_UNORDERED
    static_assert(cx::rt::is_same<Allocator,std::allocator<Value>>::value,
                  "selected unordered owner requires actual std::allocator<Value>");
#else
    static_assert(std::is_same_v<Allocator,std::allocator<Value>>,"unordered profile supports std::allocator");
#endif
    struct node;
#ifndef CX_NATIVE_SELECTED_UNORDERED
    struct node_life{
        node* current;
        explicit node_life(node* value)noexcept:current(value){}
    };
    struct owner_life{
        const table* owner;std::size_t generation=0;
        explicit owner_life(const table* value)noexcept:owner(value){}
    };
#endif
    struct node{
        Value value;
#ifndef CX_NATIVE_SELECTED_UNORDERED
        std::shared_ptr<node_life> life;
#endif
        std::size_t digest=0;
        node* bucket_next=nullptr;node* previous=nullptr;node* next=nullptr;
        template<class... A>explicit node(A&&... a)
#ifdef CX_NATIVE_SELECTED_UNORDERED
            :value{std::forward<A>(a)...}{}
#else
            :value(std::forward<A>(a)...),life(std::make_shared<node_life>(this)){}
#endif
    };
    Hash hash_;
    Equal equal_;
#ifndef CX_NATIVE_SELECTED_UNORDERED
    float maximum_load_=1.0f;
#endif
    node** buckets_=nullptr;
    std::size_t bucket_count_=0,size_=0;
    node* first_=nullptr;node* last_=nullptr;
#ifndef CX_NATIVE_SELECTED_UNORDERED
    mutable std::shared_ptr<owner_life> owner_;
    const std::shared_ptr<owner_life>& owner_state()const{
        if(!owner_)owner_=std::make_shared<owner_life>(this);return owner_;
    }
    void rebind()noexcept{if(owner_)owner_->owner=this;}
    void invalidate()noexcept{
        if(owner_){
            if(owner_->generation==std::size_t(-1)){owner_->owner=nullptr;owner_.reset();}
            else ++owner_->generation;
        }
    }
    void kill_owner()noexcept{if(owner_){owner_->owner=nullptr;owner_.reset();}}
#endif
    static node** allocate_buckets(std::size_t count){
        if(!count)return nullptr;
        std::allocator<node*> allocator;
        node** result=allocator.allocate(count);
#ifdef CX_NATIVE_SELECTED_UNORDERED
        for(std::size_t i=0;i<count;++i)std::allocator_traits<std::allocator<node*>>::construct(allocator,result+i,nullptr);
#else
        for(std::size_t i=0;i<count;++i)std::construct_at(result+i,nullptr);
#endif
        return result;
    }
    static void free_buckets(node** data,std::size_t count)noexcept{
        if(!data)return;
        std::allocator<node*> allocator;
#ifdef CX_NATIVE_SELECTED_UNORDERED
        for(std::size_t i=0;i<count;++i)std::allocator_traits<std::allocator<node*>>::destroy(allocator,data+i);
#else
        for(std::size_t i=0;i<count;++i)std::destroy_at(data+i);
#endif
        allocator.deallocate(data,count);
    }
    template<class... A>static node* create(A&&... a){
#ifdef CX_NATIVE_SELECTED_UNORDERED
        static_assert(alignof(node)<=16,"selected node alignment exceeds actual allocation provider");
        static_assert(noexcept(cx::rt::declval<node&>().~node()),"selected node destruction must be nonthrowing");
        return cx::detail::linked::create<node>(std::forward<A>(a)...);
#else
        node* result=std::allocator<node>{}.allocate(1);
        struct allocation_guard{
            node* pointer;
            ~allocation_guard(){if(pointer)std::allocator<node>{}.deallocate(pointer,1);}
        } guard{result};
        std::construct_at(result,std::forward<A>(a)...);guard.pointer=nullptr;return result;
#endif
    }
    static void dispose(node* value)noexcept{
#ifdef CX_NATIVE_SELECTED_UNORDERED
        cx::detail::linked::destroy(value);
#else
        value->life->current=nullptr;std::destroy_at(value);std::allocator<node>{}.deallocate(value,1);
#endif
    }
    struct node_guard{
        node* value;
        ~node_guard(){if(value)dispose(value);}
    };
    template<class K>std::size_t digest(const K& key)const{return static_cast<std::size_t>(hash_(key));}
    template<class K>node* find_node(const K& key,std::size_t code)const{
        if(!bucket_count_)return nullptr;
#ifdef CX_NATIVE_SELECTED_UNORDERED
        std::size_t checked=0;
#endif
        for(node* value=buckets_[code%bucket_count_];value;value=value->bucket_next){
#ifdef CX_NATIVE_SELECTED_UNORDERED
            if(++checked>size_)__builtin_trap();
#endif
            if(value->digest==code && equal_(KeyOf{}(value->value),key))return value;
        }
        return nullptr;
    }
    std::size_t minimum_buckets(std::size_t count)const{
        if(!count)return 0;
#ifdef CX_NATIVE_SELECTED_UNORDERED
        if(count>max_size())throw std::length_error("selected hash entry limit");
        std::size_t result=8;
        while(result/2<count)result*=2;
        return result;
#else
        const double required=static_cast<double>(count)/static_cast<double>(maximum_load_);
        if(required>static_cast<double>(max_bucket_count()))__builtin_trap();
        auto result=static_cast<std::size_t>(required);
        if(static_cast<double>(result)*maximum_load_<static_cast<double>(count))++result;
        return result?result:1;
#endif
    }
    void room(){
#ifdef CX_NATIVE_SELECTED_UNORDERED
        if(size_==max_size())throw std::length_error("selected hash entry limit");
#else
        if(size_==max_size())__builtin_trap();
#endif
        const auto required=minimum_buckets(size_+1);
        if(bucket_count_>=required)return;
        std::size_t next=bucket_count_?(bucket_count_>max_bucket_count()/2?max_bucket_count():bucket_count_*2):8;
        if(next<required)next=required;rehash(next);
    }
    void link(node* value)noexcept{
        const auto bucket=value->digest%bucket_count_;
        value->bucket_next=buckets_[bucket];buckets_[bucket]=value;
        value->previous=last_;value->next=nullptr;
        if(last_)last_->next=value;else first_=value;
        last_=value;++size_;
    }
    node* unlink(node* value)noexcept{
        const auto bucket=value->digest%bucket_count_;
        node** link=std::addressof(buckets_[bucket]);
        while(*link && *link!=value)link=std::addressof((*link)->bucket_next);
        if(!*link)__builtin_trap();*link=value->bucket_next;
        node* next=value->next;
        if(value->previous)value->previous->next=value->next;else first_=value->next;
        if(value->next)value->next->previous=value->previous;else last_=value->previous;
        --size_;dispose(value);return next;
    }
    void clear_nodes()noexcept{
        node* current=first_;first_=last_=nullptr;size_=0;
        for(std::size_t i=0;i<bucket_count_;++i)buckets_[i]=nullptr;
        while(current){node* next=current->next;dispose(current);current=next;}
    }
    void release()noexcept{
#ifndef CX_NATIVE_SELECTED_UNORDERED
        kill_owner();
#endif
        clear_nodes();free_buckets(buckets_,bucket_count_);buckets_=nullptr;bucket_count_=0;
    }
    template<class F>void build(F&& operation){
        struct guard{table* owner;bool complete=false;~guard(){if(!complete)owner->release();}} cleanup{this};
        std::forward<F>(operation)();cleanup.complete=true;
    }
    void steal(table& other)noexcept{
        buckets_=other.buckets_;bucket_count_=other.bucket_count_;size_=other.size_;first_=other.first_;last_=other.last_;
#ifndef CX_NATIVE_SELECTED_UNORDERED
        owner_=std::move(other.owner_);rebind();
#endif
        other.buckets_=nullptr;other.bucket_count_=other.size_=0;other.first_=other.last_=nullptr;
    }
    const void* iterator_owner()const noexcept{
#ifdef CX_NATIVE_SELECTED_UNORDERED
        // Swapping or stealing the buckets transfers their iterators too.
        // A rehash invalidates them. Distinguish never-allocated empty tables.
        if(buckets_)return buckets_;
#endif
        return this;
    }
    template<bool Const,bool Local>class cursor{
        friend class table;
        template<bool,bool>friend class cursor;
#ifdef CX_NATIVE_SELECTED_UNORDERED
        const void* owner_=nullptr;
        node* position_=nullptr;
        cursor(const table* owner,node* value,std::size_t=0)noexcept:owner_(owner->iterator_owner()),position_(value){}
        const void* owner()const noexcept{if(!owner_)__builtin_trap();return owner_;}
        node* checked()const noexcept{owner();return position_;}
#else
        std::shared_ptr<owner_life> owner_;
        std::shared_ptr<node_life> node_;
        std::size_t generation_=0,bucket_=0;
        cursor(const table* owner,node* value,std::size_t bucket=0)
            :owner_(owner->owner_state()),node_(value?value->life:std::shared_ptr<node_life>{}),
             generation_(owner_->generation),bucket_(bucket){}
        const table* owner()const noexcept{
            if(!owner_ || !owner_->owner || owner_->generation!=generation_)__builtin_trap();return owner_->owner;
        }
        node* checked()const noexcept{
            owner();if(!node_)return nullptr;
            if(!node_->current)__builtin_trap();return node_->current;
        }
#endif
    public:
        using value_type=Value;using difference_type=std::ptrdiff_t;
        using iterator_category=std::forward_iterator_tag;using iterator_concept=std::forward_iterator_tag;
        using reference=std::conditional_t<Const || !Mutable,const Value&,Value&>;
        using pointer=std::conditional_t<Const || !Mutable,const Value*,Value*>;
        cursor()noexcept=default;
        template<bool Other>requires(Const && !Other)
        cursor(const cursor<Other,Local>& other)noexcept
#ifdef CX_NATIVE_SELECTED_UNORDERED
            :owner_(other.owner_),position_(other.position_){}
#else
            :owner_(other.owner_),node_(other.node_),generation_(other.generation_),bucket_(other.bucket_){}
#endif
        reference operator*()const noexcept{node* value=checked();if(!value)__builtin_trap();return value->value;}
        pointer operator->()const noexcept{return std::addressof(**this);}
        cursor& operator++()noexcept{
            node* value=checked();if(!value)__builtin_trap();
            node* next=Local?value->bucket_next:value->next;
#ifdef CX_NATIVE_SELECTED_UNORDERED
            position_=next;return *this;
#else
            node_=next?next->life:std::shared_ptr<node_life>{};return *this;
#endif
        }
        cursor operator++(int)noexcept{auto result=*this;++*this;return result;}
        template<bool Other>bool operator==(const cursor<Other,Local>& other)const noexcept{
#ifdef CX_NATIVE_SELECTED_UNORDERED
            return owner_==other.owner_&&position_==other.position_;
#else
            if(!owner_ && !other.owner_)return true;
            owner();other.owner();checked();other.checked();
            if(owner_.get()!=other.owner_.get() || (Local && bucket_!=other.bucket_))__builtin_trap();
            return node_.get()==other.node_.get();
#endif
        }
    };
public:
    using value_type=Value;using key_type=Key;using hasher=Hash;using key_equal=Equal;using allocator_type=Allocator;
    using size_type=std::size_t;using difference_type=std::ptrdiff_t;
    using iterator=cursor<!Mutable,false>;using const_iterator=cursor<true,false>;
#ifdef CX_NATIVE_SELECTED_UNORDERED
    static constexpr std::size_t selected_maximum_entries=1048576;
    table():hash_(),equal_(){}
    explicit table(std::size_t count,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& =Allocator())
        :hash_(hash),equal_(equal){rehash(count);}
    explicit table(const Allocator&):table(){}
    table(const table& other):hash_(other.hash_),equal_(other.equal_){
        build([&]{rehash(other.bucket_count_);for(node* value=other.first_;value;value=value->next)emplace(value->value);});
    }
    table(table&& other)noexcept(noexcept(Hash(std::move(other.hash_)))&&noexcept(Equal(std::move(other.equal_))))
        :hash_(std::move(other.hash_)),equal_(std::move(other.equal_)){steal(other);}
    ~table()noexcept{release();}
    table& operator=(const table& other){
        static_assert(noexcept(hash_=other.hash_)&&noexcept(equal_=other.equal_),
                      "selected hash/equality copy assignment must be nonthrowing");
        if(this!=&other){table staged(other);release();hash_=staged.hash_;equal_=staged.equal_;steal(staged);}
        return *this;
    }
    table& operator=(table&& other)noexcept(noexcept(hash_=std::move(other.hash_))&&noexcept(equal_=std::move(other.equal_))){
        static_assert(noexcept(hash_=std::move(other.hash_))&&noexcept(equal_=std::move(other.equal_)),
                      "selected hash/equality move assignment must be nonthrowing");
        if(this!=&other){release();hash_=std::move(other.hash_);equal_=std::move(other.equal_);steal(other);}
        return *this;
    }
#else
    using local_iterator=cursor<!Mutable,true>;using const_local_iterator=cursor<true,true>;
    table()requires(std::is_default_constructible_v<Hash> && std::is_default_constructible_v<Equal>):hash_(),equal_(){}
    explicit table(std::size_t count,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& =Allocator())
        :hash_(hash),equal_(equal){rehash(count);}
    explicit table(const Allocator&):table(){}
    table(const table& other)requires std::is_copy_constructible_v<Value>
        :hash_(other.hash_),equal_(other.equal_),maximum_load_(other.maximum_load_){
        build([&]{rehash(other.bucket_count_);for(node* value=other.first_;value;value=value->next)emplace(value->value);});
    }
    table(const table&)requires(!std::is_copy_constructible_v<Value>)=delete;
    table(table&& other)noexcept(std::is_nothrow_move_constructible_v<Hash> && std::is_nothrow_move_constructible_v<Equal>)
        :hash_(std::move(other.hash_)),equal_(std::move(other.equal_)),maximum_load_(other.maximum_load_){steal(other);}
    table(const table& other,const Allocator&)requires std::is_copy_constructible_v<Value>:table(other){}
    table(table&& other,const Allocator&)noexcept(noexcept(table(std::move(other)))):table(std::move(other)){}
    ~table(){release();}
    table& operator=(const table& other)requires std::is_copy_constructible_v<Value>{
        if(this!=std::addressof(other)){table temporary(other);swap(temporary);}return *this;
    }
    table& operator=(const table&)requires(!std::is_copy_constructible_v<Value>)=delete;
    table& operator=(table&& other)noexcept(std::is_nothrow_move_assignable_v<Hash> && std::is_nothrow_move_assignable_v<Equal>){
        if(this!=std::addressof(other)){
            release();hash_=std::move(other.hash_);equal_=std::move(other.equal_);maximum_load_=other.maximum_load_;steal(other);
        }return *this;
    }
#endif
    iterator begin()noexcept{return iterator(this,first_);}
    const_iterator begin()const noexcept{return const_iterator(this,first_);}
    const_iterator cbegin()const noexcept{return begin();}
    iterator end()noexcept{return iterator(this,nullptr);}
    const_iterator end()const noexcept{return const_iterator(this,nullptr);}
    const_iterator cend()const noexcept{return end();}
#ifndef CX_NATIVE_SELECTED_UNORDERED
    local_iterator begin(std::size_t index)noexcept{
        if(index>=bucket_count_)__builtin_trap();return local_iterator(this,buckets_[index],index);
    }
    const_local_iterator begin(std::size_t index)const noexcept{
        if(index>=bucket_count_)__builtin_trap();return const_local_iterator(this,buckets_[index],index);
    }
    const_local_iterator cbegin(std::size_t index)const noexcept{return begin(index);}
    local_iterator end(std::size_t index)noexcept{
        if(index>=bucket_count_)__builtin_trap();return local_iterator(this,nullptr,index);
    }
    const_local_iterator end(std::size_t index)const noexcept{
        if(index>=bucket_count_)__builtin_trap();return const_local_iterator(this,nullptr,index);
    }
    const_local_iterator cend(std::size_t index)const noexcept{return end(index);}
#endif
    bool empty()const noexcept{return !size_;}
    std::size_t size()const noexcept{return size_;}
    std::size_t max_size()const noexcept{
        constexpr std::size_t extent=std::size_t(__PTRDIFF_MAX__)/sizeof(node);
#ifdef CX_NATIVE_SELECTED_UNORDERED
        return extent<selected_maximum_entries?extent:selected_maximum_entries;
#else
        return extent;
#endif
    }
    Allocator get_allocator()const noexcept{return {};}
    Hash hash_function()const{return hash_;}
    Equal key_eq()const{return equal_;}
    template<class K>iterator find(const K& key){return iterator(this,size_?find_node(key,digest(key)):nullptr);}
    template<class K>const_iterator find(const K& key)const{return const_iterator(this,size_?find_node(key,digest(key)):nullptr);}
    template<class K>bool contains(const K& key)const{return size_ && find_node(key,digest(key));}
    template<class K>std::size_t count(const K& key)const{return contains(key)?1:0;}
    template<class K>std::pair<iterator,iterator> equal_range(const K& key){
        auto first=find(key);auto last=first;if(first!=end())++last;return {first,last};
    }
    template<class K>std::pair<const_iterator,const_iterator> equal_range(const K& key)const{
        auto first=find(key);auto last=first;if(first!=end())++last;return {first,last};
    }
    template<class... A>std::pair<iterator,bool> emplace(A&&... a){
        node_guard value{create(std::forward<A>(a)...)};
        const auto code=digest(KeyOf{}(value.value->value));
        if(node* found=find_node(KeyOf{}(value.value->value),code))return {iterator(this,found),false};
#ifndef CX_NATIVE_SELECTED_UNORDERED
        owner_state();
#endif
        room();value.value->digest=code;node* inserted=value.value;link(inserted);value.value=nullptr;
        return {iterator(this,inserted),true};
    }
    template<class K,class... A>std::pair<iterator,bool> emplace_key(const K& key,A&&... a){
        const auto code=digest(key);
        if(node* found=find_node(key,code))return {iterator(this,found),false};
#ifndef CX_NATIVE_SELECTED_UNORDERED
        owner_state();
#endif
        node_guard value{create(std::forward<A>(a)...)};
        room();value.value->digest=code;node* inserted=value.value;link(inserted);value.value=nullptr;
        return {iterator(this,inserted),true};
    }
    iterator erase(const_iterator where)noexcept{
        if(where.owner()!=iterator_owner())__builtin_trap();node* value=where.checked();if(!value)__builtin_trap();
        node* next=unlink(value);return iterator(this,next);
    }
    iterator erase(const_iterator first,const_iterator last)noexcept{
        if(first.owner()!=iterator_owner() || last.owner()!=iterator_owner())__builtin_trap();
        while(first!=last)first=erase(first);return iterator(this,last.checked());
    }
    template<class K>std::size_t erase_key(const K& key){
        if(!size_)return 0;
        node* value=find_node(key,digest(key));if(!value)return 0;unlink(value);return 1;
    }
    void clear()noexcept{
#ifndef CX_NATIVE_SELECTED_UNORDERED
        invalidate();
#endif
        clear_nodes();
    }
#ifdef CX_NATIVE_SELECTED_UNORDERED
    void swap(table& other)noexcept{
        if(this==&other)return;
        using std::swap;
        static_assert(noexcept(swap(hash_,other.hash_)) && noexcept(swap(equal_,other.equal_)),
                      "selected hash/equality swap must be nonthrowing");
        swap(hash_,other.hash_);swap(equal_,other.equal_);
        swap(buckets_,other.buckets_);swap(bucket_count_,other.bucket_count_);swap(size_,other.size_);
        swap(first_,other.first_);swap(last_,other.last_);
    }
#else
    void swap(table& other)noexcept(std::is_nothrow_swappable_v<Hash> && std::is_nothrow_swappable_v<Equal>){
        if(this==std::addressof(other))return;
        using std::swap;swap(hash_,other.hash_);swap(equal_,other.equal_);swap(maximum_load_,other.maximum_load_);
        swap(buckets_,other.buckets_);swap(bucket_count_,other.bucket_count_);swap(size_,other.size_);
        swap(first_,other.first_);swap(last_,other.last_);owner_.swap(other.owner_);rebind();other.rebind();
    }
#endif
    std::size_t bucket_count()const noexcept{return bucket_count_;}
    std::size_t max_bucket_count()const noexcept{
#ifdef CX_NATIVE_SELECTED_UNORDERED
        return 2*selected_maximum_entries;
#else
        return std::size_t(__PTRDIFF_MAX__)/sizeof(node*);
#endif
    }
    template<class K>std::size_t bucket(const K& key)const{return bucket_count_?digest(key)%bucket_count_:0;}
    std::size_t bucket_size(std::size_t index)const{
        if(index>=bucket_count_)__builtin_trap();std::size_t count=0;
        for(node* value=buckets_[index];value;value=value->bucket_next)++count;return count;
    }
#ifndef CX_NATIVE_SELECTED_UNORDERED
    float load_factor()const noexcept{return bucket_count_?float(size_)/float(bucket_count_):0.0f;}
    float max_load_factor()const noexcept{return maximum_load_;}
    void max_load_factor(float value)noexcept{
        if(!(value>0.0f) || value>std::numeric_limits<float>::max())__builtin_trap();maximum_load_=value;
    }
#endif
    void rehash(std::size_t requested){
        const auto minimum=minimum_buckets(size_);if(requested<minimum)requested=minimum;
#ifdef CX_NATIVE_SELECTED_UNORDERED
        if(requested>max_bucket_count())throw std::length_error("selected hash bucket limit");
        if(requested){std::size_t rounded=8;while(rounded<requested)rounded*=2;requested=rounded;}
#else
        if(requested>max_bucket_count())__builtin_trap();
#endif
        if(requested==bucket_count_)return;
        node** replacement=allocate_buckets(requested);
        for(node* value=first_;value;value=value->next){
            const auto index=value->digest%requested;value->bucket_next=replacement[index];replacement[index]=value;
        }
        free_buckets(buckets_,bucket_count_);buckets_=replacement;bucket_count_=requested;
#ifndef CX_NATIVE_SELECTED_UNORDERED
        invalidate();
#endif
    }
    void reserve(std::size_t count){
#ifdef CX_NATIVE_SELECTED_UNORDERED
        const auto minimum=minimum_buckets(count);if(minimum>bucket_count_)rehash(minimum);
#else
        if(count>max_size())__builtin_trap();rehash(minimum_buckets(count));
#endif
    }
};
#ifndef CX_NATIVE_SELECTED_UNORDERED
template<class Hash,class Equal,class Key,class K>concept transparent_lookup=requires{
    typename Hash::is_transparent;typename Equal::is_transparent;
} && std::is_invocable_v<const Hash&,const K&> &&
    std::is_invocable_r_v<bool,const Equal&,const Key&,const K&>;
#endif
}
