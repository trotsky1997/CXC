// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "memory.hpp"
#include "ranges.hpp"
#include "text_hash.hpp"
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>
namespace cx::detail::unordered{
template<class Key,class Value,class KeyOf,class Hash,class Equal,class Allocator,bool Mutable>class table{
    static_assert(std::is_same_v<Allocator,std::allocator<Value>>,"unordered profile supports std::allocator");
    struct node;
    struct node_life{
        node* current;
        explicit node_life(node* value)noexcept:current(value){}
    };
    struct owner_life{
        const table* owner;std::size_t generation=0;
        explicit owner_life(const table* value)noexcept:owner(value){}
    };
    struct node{
        Value value;
        std::shared_ptr<node_life> life;
        std::size_t digest=0;
        node* bucket_next=nullptr;node* previous=nullptr;node* next=nullptr;
        template<class... A>explicit node(A&&... a)
            :value(std::forward<A>(a)...),life(std::make_shared<node_life>(this)){}
    };
    Hash hash_;
    Equal equal_;
    float maximum_load_=1.0f;
    node** buckets_=nullptr;
    std::size_t bucket_count_=0,size_=0;
    node* first_=nullptr;node* last_=nullptr;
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
    static node** allocate_buckets(std::size_t count){
        if(!count)return nullptr;
        node** result=std::allocator<node*>{}.allocate(count);
        for(std::size_t i=0;i<count;++i)std::construct_at(result+i,nullptr);return result;
    }
    static void free_buckets(node** data,std::size_t count)noexcept{
        if(!data)return;
        for(std::size_t i=0;i<count;++i)std::destroy_at(data+i);
        std::allocator<node*>{}.deallocate(data,count);
    }
    template<class... A>static node* create(A&&... a){
        node* result=std::allocator<node>{}.allocate(1);
        struct allocation_guard{
            node* pointer;
            ~allocation_guard(){if(pointer)std::allocator<node>{}.deallocate(pointer,1);}
        } guard{result};
        std::construct_at(result,std::forward<A>(a)...);guard.pointer=nullptr;return result;
    }
    static void dispose(node* value)noexcept{
        value->life->current=nullptr;std::destroy_at(value);std::allocator<node>{}.deallocate(value,1);
    }
    struct node_guard{
        node* value;
        ~node_guard(){if(value)dispose(value);}
    };
    template<class K>std::size_t digest(const K& key)const{return static_cast<std::size_t>(hash_(key));}
    template<class K>node* find_node(const K& key,std::size_t code)const{
        if(!bucket_count_)return nullptr;
        for(node* value=buckets_[code%bucket_count_];value;value=value->bucket_next)
            if(value->digest==code && equal_(KeyOf{}(value->value),key))return value;
        return nullptr;
    }
    std::size_t minimum_buckets(std::size_t count)const{
        if(!count)return 0;
        const double required=static_cast<double>(count)/static_cast<double>(maximum_load_);
        if(required>static_cast<double>(max_bucket_count()))__builtin_trap();
        auto result=static_cast<std::size_t>(required);
        if(static_cast<double>(result)*maximum_load_<static_cast<double>(count))++result;
        return result?result:1;
    }
    void room(){
        if(size_==max_size())__builtin_trap();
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
    void release()noexcept{kill_owner();clear_nodes();free_buckets(buckets_,bucket_count_);buckets_=nullptr;bucket_count_=0;}
    template<class F>void build(F&& operation){
        struct guard{table* owner;bool complete=false;~guard(){if(!complete)owner->release();}} cleanup{this};
        std::forward<F>(operation)();cleanup.complete=true;
    }
    void steal(table& other)noexcept{
        buckets_=other.buckets_;bucket_count_=other.bucket_count_;size_=other.size_;first_=other.first_;last_=other.last_;
        owner_=std::move(other.owner_);rebind();
        other.buckets_=nullptr;other.bucket_count_=other.size_=0;other.first_=other.last_=nullptr;
    }
    template<bool Const,bool Local>class cursor{
        friend class table;
        template<bool,bool>friend class cursor;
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
    public:
        using value_type=Value;using difference_type=std::ptrdiff_t;
        using iterator_category=std::forward_iterator_tag;using iterator_concept=std::forward_iterator_tag;
        using reference=std::conditional_t<Const || !Mutable,const Value&,Value&>;
        using pointer=std::conditional_t<Const || !Mutable,const Value*,Value*>;
        cursor()noexcept=default;
        template<bool Other>requires(Const && !Other)
        cursor(const cursor<Other,Local>& other)noexcept
            :owner_(other.owner_),node_(other.node_),generation_(other.generation_),bucket_(other.bucket_){}
        reference operator*()const noexcept{node* value=checked();if(!value)__builtin_trap();return value->value;}
        pointer operator->()const noexcept{return std::addressof(**this);}
        cursor& operator++()noexcept{
            node* value=checked();if(!value)__builtin_trap();
            node* next=Local?value->bucket_next:value->next;
            node_=next?next->life:std::shared_ptr<node_life>{};return *this;
        }
        cursor operator++(int)noexcept{auto result=*this;++*this;return result;}
        template<bool Other>bool operator==(const cursor<Other,Local>& other)const noexcept{
            if(!owner_ && !other.owner_)return true;
            owner();other.owner();checked();other.checked();
            if(owner_.get()!=other.owner_.get() || (Local && bucket_!=other.bucket_))__builtin_trap();
            return node_.get()==other.node_.get();
        }
    };
public:
    using value_type=Value;using key_type=Key;using hasher=Hash;using key_equal=Equal;using allocator_type=Allocator;
    using size_type=std::size_t;using difference_type=std::ptrdiff_t;
    using iterator=cursor<!Mutable,false>;using const_iterator=cursor<true,false>;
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
    iterator begin()noexcept{return iterator(this,first_);}
    const_iterator begin()const noexcept{return const_iterator(this,first_);}
    const_iterator cbegin()const noexcept{return begin();}
    iterator end()noexcept{return iterator(this,nullptr);}
    const_iterator end()const noexcept{return const_iterator(this,nullptr);}
    const_iterator cend()const noexcept{return end();}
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
    bool empty()const noexcept{return !size_;}
    std::size_t size()const noexcept{return size_;}
    std::size_t max_size()const noexcept{return std::size_t(__PTRDIFF_MAX__)/sizeof(node);}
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
        owner_state();room();value.value->digest=code;node* inserted=value.value;link(inserted);value.value=nullptr;
        return {iterator(this,inserted),true};
    }
    template<class K,class... A>std::pair<iterator,bool> emplace_key(const K& key,A&&... a){
        const auto code=digest(key);
        if(node* found=find_node(key,code))return {iterator(this,found),false};
        owner_state();node_guard value{create(std::forward<A>(a)...)};
        room();value.value->digest=code;node* inserted=value.value;link(inserted);value.value=nullptr;
        return {iterator(this,inserted),true};
    }
    iterator erase(const_iterator where)noexcept{
        if(where.owner()!=this)__builtin_trap();node* value=where.checked();if(!value)__builtin_trap();
        node* next=unlink(value);return iterator(this,next);
    }
    iterator erase(const_iterator first,const_iterator last)noexcept{
        if(first.owner()!=this || last.owner()!=this)__builtin_trap();
        while(first!=last)first=erase(first);return iterator(this,last.checked());
    }
    template<class K>std::size_t erase_key(const K& key){
        if(!size_)return 0;
        node* value=find_node(key,digest(key));if(!value)return 0;unlink(value);return 1;
    }
    void clear()noexcept{invalidate();clear_nodes();}
    void swap(table& other)noexcept(std::is_nothrow_swappable_v<Hash> && std::is_nothrow_swappable_v<Equal>){
        if(this==std::addressof(other))return;
        using std::swap;swap(hash_,other.hash_);swap(equal_,other.equal_);swap(maximum_load_,other.maximum_load_);
        swap(buckets_,other.buckets_);swap(bucket_count_,other.bucket_count_);swap(size_,other.size_);
        swap(first_,other.first_);swap(last_,other.last_);owner_.swap(other.owner_);rebind();other.rebind();
    }
    std::size_t bucket_count()const noexcept{return bucket_count_;}
    std::size_t max_bucket_count()const noexcept{return std::size_t(__PTRDIFF_MAX__)/sizeof(node*);}
    template<class K>std::size_t bucket(const K& key)const{return bucket_count_?digest(key)%bucket_count_:0;}
    std::size_t bucket_size(std::size_t index)const{
        if(index>=bucket_count_)__builtin_trap();std::size_t count=0;
        for(node* value=buckets_[index];value;value=value->bucket_next)++count;return count;
    }
    float load_factor()const noexcept{return bucket_count_?float(size_)/float(bucket_count_):0.0f;}
    float max_load_factor()const noexcept{return maximum_load_;}
    void max_load_factor(float value)noexcept{
        if(!(value>0.0f) || value>std::numeric_limits<float>::max())__builtin_trap();maximum_load_=value;
    }
    void rehash(std::size_t requested){
        const auto minimum=minimum_buckets(size_);if(requested<minimum)requested=minimum;
        if(requested>max_bucket_count())__builtin_trap();if(requested==bucket_count_)return;
        node** replacement=allocate_buckets(requested);
        for(node* value=first_;value;value=value->next){
            const auto index=value->digest%requested;value->bucket_next=replacement[index];replacement[index]=value;
        }
        free_buckets(buckets_,bucket_count_);buckets_=replacement;bucket_count_=requested;invalidate();
    }
    void reserve(std::size_t count){if(count>max_size())__builtin_trap();rehash(minimum_buckets(count));}
};
template<class Hash,class Equal,class Key,class K>concept transparent_lookup=requires{
    typename Hash::is_transparent;typename Equal::is_transparent;
} && std::is_invocable_v<const Hash&,const K&> &&
    std::is_invocable_r_v<bool,const Equal&,const Key&,const K&>;
}
