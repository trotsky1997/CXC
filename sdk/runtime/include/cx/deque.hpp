// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/deque.hpp is the freestanding owning sequence; use <deque> when hosted"
#endif
#ifndef _GLIBCXX_DEQUE
#define _GLIBCXX_DEQUE 1
#endif
#include "memory.hpp"
#include "ranges.hpp"
#include <algorithm>
#include <compare>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <type_traits>
#include <utility>
namespace std{
template<class T,class Allocator=allocator<T>>class deque{
    static_assert(is_same_v<Allocator,allocator<T>>,"freestanding deque supports std::allocator");
    static_assert(is_same_v<T,remove_cv_t<T>> && is_object_v<T>);
    struct anchor{
        const deque* owner;
        size_t generation=0;
        explicit anchor(const deque* value)noexcept:owner(value){}
    };
    T** map_=nullptr;
    size_t capacity_=0,first_=0,size_=0;
    ptrdiff_t base_=0;
    mutable shared_ptr<anchor> anchor_;
    const shared_ptr<anchor>& state()const{
        if(!anchor_)anchor_=make_shared<anchor>(this);
        return anchor_;
    }
    void rebind()noexcept{if(anchor_)anchor_->owner=this;}
    void invalidate_all()noexcept{
        base_=0;
        if(anchor_){
            if(anchor_->generation==size_t(-1)){anchor_->owner=nullptr;anchor_.reset();}
            else ++anchor_->generation;
        }
    }
    void kill_anchor()noexcept{if(anchor_){anchor_->owner=nullptr;anchor_.reset();}}
    T*& slot(size_t index)noexcept{return map_[(first_+index)%capacity_];}
    T* node(size_t index)const noexcept{return map_[(first_+index)%capacity_];}
    static T** allocate_map(size_t count){
        if(!count)return nullptr;
        T** result=allocator<T*>{}.allocate(count);
        for(size_t i=0;i<count;++i)std::construct_at(result+i,nullptr);
        return result;
    }
    static void free_map(T** map,size_t count)noexcept{
        if(!map)return;
        for(size_t i=0;i<count;++i)std::destroy_at(map+i);
        allocator<T*>{}.deallocate(map,count);
    }
    void replace_map(size_t count){
        T** replacement=allocate_map(count);
        for(size_t i=0;i<size_;++i)replacement[i]=node(i);
        free_map(map_,capacity_);map_=replacement;capacity_=count;first_=0;
    }
    void room(){
        if(size_==max_size())__builtin_trap();
        if(size_<capacity_)return;
        size_t next=capacity_?(capacity_>max_size()/2?max_size():capacity_*2):8;
        if(next<size_+1)next=size_+1;
        replace_map(next);
    }
    template<class... A>static T* create(A&&... a){
        T* result=allocator<T>{}.allocate(1);
        struct allocation_guard{
            T* pointer;
            ~allocation_guard(){if(pointer)allocator<T>{}.deallocate(pointer,1);}
        } guard{result};
        std::construct_at(result,std::forward<A>(a)...);guard.pointer=nullptr;return result;
    }
    static void dispose(T* object)noexcept{
        std::destroy_at(object);allocator<T>{}.deallocate(object,1);
    }
    void clear_nodes()noexcept{
        while(size_){T* object=node(size_-1);slot(size_-1)=nullptr;--size_;dispose(object);}
        first_=0;base_=0;
    }
    void release()noexcept{
        kill_anchor();clear_nodes();free_map(map_,capacity_);map_=nullptr;capacity_=0;
    }
    template<class F>void build(F&& body){
        struct construction_guard{
            deque* owner;bool completed=false;
            ~construction_guard(){if(!completed)owner->release();}
        } guard{this};
        std::forward<F>(body)();guard.completed=true;
    }
    void steal(deque& other)noexcept{
        map_=other.map_;capacity_=other.capacity_;first_=other.first_;size_=other.size_;base_=other.base_;
        anchor_=std::move(other.anchor_);rebind();
        other.map_=nullptr;other.capacity_=other.first_=other.size_=0;other.base_=0;
    }
    template<bool Const>class cursor{
        friend class deque;
        template<bool>friend class cursor;
        shared_ptr<anchor> state_;
        ptrdiff_t position_=0;
        size_t generation_=0;
        bool end_=true;
        cursor(const deque* owner,size_t index)
            :state_(owner->state()),position_(owner->base_+ptrdiff_t(index)),
             generation_(state_->generation),end_(index==owner->size_){}
        const deque* owner()const noexcept{
            if(!state_ || !state_->owner || state_->generation!=generation_)__builtin_trap();
            const deque* result=state_->owner;
            const auto last=result->base_+ptrdiff_t(result->size_);
            if(position_<result->base_ || position_>last || (end_?position_!=last:position_==last))__builtin_trap();
            return result;
        }
        template<bool Other>void compatible(const cursor<Other>& other)const noexcept{
            owner();other.owner();if(state_.get()!=other.state_.get())__builtin_trap();
        }
        void advance(ptrdiff_t count)noexcept{
            const deque* sequence=owner();
            const auto index=position_-sequence->base_;
            const auto remaining=ptrdiff_t(sequence->size_)-index;
            if(count>remaining || count< -index)__builtin_trap();
            position_+=count;end_=position_==sequence->base_+ptrdiff_t(sequence->size_);
        }
    public:
        using value_type=T;using difference_type=ptrdiff_t;
        using iterator_category=random_access_iterator_tag;
        using iterator_concept=random_access_iterator_tag;
        using reference=conditional_t<Const,const T&,T&>;
        using pointer=conditional_t<Const,const T*,T*>;
        cursor()noexcept=default;
        template<bool Other>requires(Const && !Other)
        cursor(const cursor<Other>& other)noexcept:state_(other.state_),position_(other.position_),
            generation_(other.generation_),end_(other.end_){}
        reference operator*()const noexcept{
            const deque* sequence=owner();if(end_)__builtin_trap();
            const auto index=size_t(position_-sequence->base_);
            if constexpr(Const)return *sequence->node(index);
            else return *const_cast<deque*>(sequence)->node(index);
        }
        pointer operator->()const noexcept{return std::addressof(**this);}
        reference operator[](difference_type n)const noexcept{return *(*this+n);}
        cursor& operator++()noexcept{advance(1);return *this;}
        cursor operator++(int)noexcept{auto result=*this;++*this;return result;}
        cursor& operator--()noexcept{advance(-1);return *this;}
        cursor operator--(int)noexcept{auto result=*this;--*this;return result;}
        cursor& operator+=(difference_type n)noexcept{advance(n);return *this;}
        cursor& operator-=(difference_type n)noexcept{
            if(n==(-__PTRDIFF_MAX__-1))__builtin_trap();advance(-n);return *this;
        }
        friend cursor operator+(cursor value,difference_type n)noexcept{value+=n;return value;}
        friend cursor operator+(difference_type n,cursor value)noexcept{value+=n;return value;}
        friend cursor operator-(cursor value,difference_type n)noexcept{value-=n;return value;}
        template<bool Other>difference_type operator-(const cursor<Other>& other)const noexcept{
            compatible(other);return position_-other.position_;
        }
        template<bool Other>bool operator==(const cursor<Other>& other)const noexcept{
            if(!state_ && !other.state_)return true;compatible(other);return position_==other.position_;
        }
        template<bool Other>strong_ordering operator<=>(const cursor<Other>& other)const noexcept{
            compatible(other);return position_<=>other.position_;
        }
    };
    template<bool C>size_t index_of(const cursor<C>& position,bool allow_end=true)const noexcept{
        const deque* owner=position.owner();
        if(owner!=this || (!allow_end && position.end_))__builtin_trap();
        return size_t(position.position_-base_);
    }
public:
    using value_type=T;using allocator_type=Allocator;using size_type=size_t;using difference_type=ptrdiff_t;
    using reference=T&;using const_reference=const T&;using pointer=T*;using const_pointer=const T*;
    using iterator=cursor<false>;using const_iterator=cursor<true>;
    using reverse_iterator=std::reverse_iterator<iterator>;
    using const_reverse_iterator=std::reverse_iterator<const_iterator>;
    deque()noexcept=default;
    explicit deque(const Allocator&)noexcept{}
    explicit deque(size_t count,const Allocator& =Allocator())requires is_default_constructible_v<T>{
        build([&]{while(count--)emplace_back();});
    }
    deque(size_t count,const T& value,const Allocator& =Allocator())requires is_copy_constructible_v<T>{
        build([&]{while(count--)emplace_back(value);});
    }
    template<input_iterator It,sentinel_for<It> End>deque(It first,End last,const Allocator& =Allocator()){
        build([&]{for(;first!=last;++first)emplace_back(*first);});
    }
    template<ranges::input_range R>requires is_constructible_v<T,ranges::range_reference_t<R>>
    deque(from_range_t,R&& source,const Allocator& =Allocator()){
        build([&]{for(auto&& item:source)emplace_back(std::forward<decltype(item)>(item));});
    }
    deque(initializer_list<T> values,const Allocator& a=Allocator()):deque(values.begin(),values.end(),a){}
    deque(const deque& other)requires is_copy_constructible_v<T>{
        build([&]{for(size_t i=0;i<other.size_;++i)emplace_back(other[i]);});
    }
    deque(const deque&)requires(!is_copy_constructible_v<T>)=delete;
    deque(deque&& other)noexcept{steal(other);}
    deque(const deque& other,const Allocator&)requires is_copy_constructible_v<T>:deque(other){}
    deque(deque&& other,const Allocator&)noexcept:deque(std::move(other)){}
    ~deque(){release();}
    deque& operator=(const deque& other)requires is_copy_constructible_v<T>{
        if(this!=std::addressof(other)){deque temporary(other);swap(temporary);}return *this;
    }
    deque& operator=(const deque&)requires(!is_copy_constructible_v<T>)=delete;
    deque& operator=(deque&& other)noexcept{
        if(this!=std::addressof(other)){release();steal(other);}return *this;
    }
    deque& operator=(initializer_list<T> values){assign(values);return *this;}
    allocator_type get_allocator()const noexcept{return {};}
    [[nodiscard]]bool empty()const noexcept{return !size_;}
    size_t size()const noexcept{return size_;}
    size_t max_size()const noexcept{return size_t(__PTRDIFF_MAX__)/sizeof(T*);}
    reference operator[](size_t index)noexcept{if(index>=size_)__builtin_trap();return *node(index);}
    const_reference operator[](size_t index)const noexcept{if(index>=size_)__builtin_trap();return *node(index);}
    reference at(size_t index){return (*this)[index];}
    const_reference at(size_t index)const{return (*this)[index];}
    reference front()noexcept{return (*this)[0];}
    const_reference front()const noexcept{return (*this)[0];}
    reference back()noexcept{return (*this)[size_?size_-1:0];}
    const_reference back()const noexcept{return (*this)[size_?size_-1:0];}
    iterator begin()noexcept{return iterator(this,0);}
    const_iterator begin()const noexcept{return const_iterator(this,0);}
    const_iterator cbegin()const noexcept{return begin();}
    iterator end()noexcept{return iterator(this,size_);}
    const_iterator end()const noexcept{return const_iterator(this,size_);}
    const_iterator cend()const noexcept{return end();}
    reverse_iterator rbegin()noexcept{return reverse_iterator(end());}
    const_reverse_iterator rbegin()const noexcept{return const_reverse_iterator(end());}
    const_reverse_iterator crbegin()const noexcept{return rbegin();}
    reverse_iterator rend()noexcept{return reverse_iterator(begin());}
    const_reverse_iterator rend()const noexcept{return const_reverse_iterator(begin());}
    const_reverse_iterator crend()const noexcept{return rend();}
    template<class... A>requires is_constructible_v<T,A...>reference emplace_back(A&&... a){
        room();T* object=create(std::forward<A>(a)...);slot(size_)=object;++size_;invalidate_all();return *object;
    }
    template<class... A>requires is_constructible_v<T,A...>reference emplace_front(A&&... a){
        room();T* object=create(std::forward<A>(a)...);first_=(first_+capacity_-1)%capacity_;
        map_[first_]=object;++size_;invalidate_all();return *object;
    }
    void push_back(const T& value)requires is_copy_constructible_v<T>{emplace_back(value);}
    void push_back(T&& value)requires is_move_constructible_v<T>{emplace_back(std::move(value));}
    void push_front(const T& value)requires is_copy_constructible_v<T>{emplace_front(value);}
    void push_front(T&& value)requires is_move_constructible_v<T>{emplace_front(std::move(value));}
    void pop_back()noexcept{
        if(!size_)__builtin_trap();T* object=node(size_-1);slot(size_-1)=nullptr;--size_;
        if(!size_){first_=0;invalidate_all();}dispose(object);
    }
    void pop_front()noexcept{
        if(!size_)__builtin_trap();T* object=map_[first_];map_[first_]=nullptr;
        first_=(first_+1)%capacity_;--size_;++base_;
        if(!size_){first_=0;invalidate_all();}dispose(object);
    }
    void clear()noexcept{invalidate_all();clear_nodes();}
    void swap(deque& other)noexcept{
        using std::swap;swap(map_,other.map_);swap(capacity_,other.capacity_);swap(first_,other.first_);
        swap(size_,other.size_);swap(base_,other.base_);anchor_.swap(other.anchor_);rebind();other.rebind();
    }
    void shrink_to_fit(){
        if(capacity_!=size_){replace_map(size_);invalidate_all();}
    }
    template<class... A>requires is_constructible_v<T,A...>iterator emplace(const_iterator where,A&&... a){
        const size_t index=index_of(where);room();T* object=create(std::forward<A>(a)...);
        for(size_t i=size_;i>index;--i)slot(i)=slot(i-1);
        slot(index)=object;++size_;invalidate_all();return iterator(this,index);
    }
    iterator insert(const_iterator where,const T& value)requires is_copy_constructible_v<T>{return emplace(where,value);}
    iterator insert(const_iterator where,T&& value)requires is_move_constructible_v<T>{return emplace(where,std::move(value));}
    iterator insert(const_iterator where,size_t count,const T& value)requires is_copy_constructible_v<T>{
        const size_t index=index_of(where);for(size_t i=0;i<count;++i)emplace(cbegin()+ptrdiff_t(index+i),value);
        return iterator(this,index);
    }
    template<input_iterator It,sentinel_for<It> End>iterator insert(const_iterator where,It first,End last){
        const size_t index=index_of(where);size_t next=index;
        for(;first!=last;++first)emplace(cbegin()+ptrdiff_t(next++),*first);return iterator(this,index);
    }
    iterator insert(const_iterator where,initializer_list<T> values){return insert(where,values.begin(),values.end());}
    iterator erase(const_iterator where){
        const auto index=index_of(where,false);return erase(cbegin()+ptrdiff_t(index),cbegin()+ptrdiff_t(index+1));
    }
    iterator erase(const_iterator first,const_iterator last){
        const size_t a=index_of(first),b=index_of(last);if(a>b)__builtin_trap();
        if(a==b)return iterator(this,a);
        const size_t removed=b-a;
        if(a==0){for(size_t i=0;i<removed;++i)pop_front();return begin();}
        if(b==size_){for(size_t i=0;i<removed;++i)pop_back();return end();}
        for(size_t i=b;i>a;--i){T* object=node(i-1);slot(i-1)=nullptr;dispose(object);}
        for(size_t i=b;i<size_;++i)slot(i-removed)=slot(i);
        for(size_t i=size_-removed;i<size_;++i)slot(i)=nullptr;
        size_-=removed;invalidate_all();return iterator(this,a);
    }
    void resize(size_t count)requires is_default_constructible_v<T>{
        while(size_>count)pop_back();while(size_<count)emplace_back();
    }
    void resize(size_t count,const T& value)requires is_copy_constructible_v<T>{
        while(size_>count)pop_back();while(size_<count)emplace_back(value);
    }
    void assign(size_t count,const T& value)requires is_copy_constructible_v<T>{deque temporary(count,value);swap(temporary);}
    template<input_iterator It,sentinel_for<It> End>void assign(It first,End last){deque temporary(first,last);swap(temporary);}
    void assign(initializer_list<T> values){assign(values.begin(),values.end());}
    template<ranges::input_range R>void assign_range(R&& source){deque temporary(from_range,std::forward<R>(source));swap(temporary);}
    template<ranges::input_range R>void append_range(R&& source){
        for(auto&& value:source)emplace_back(std::forward<decltype(value)>(value));
    }
    template<ranges::input_range R>void prepend_range(R&& source){
        size_t index=0;for(auto&& value:source)emplace(cbegin()+ptrdiff_t(index++),std::forward<decltype(value)>(value));
    }
    template<ranges::input_range R>iterator insert_range(const_iterator where,R&& source){
        const size_t first=index_of(where);size_t next=first;
        for(auto&& value:source)emplace(cbegin()+ptrdiff_t(next++),std::forward<decltype(value)>(value));
        return iterator(this,first);
    }
};
template<input_iterator It,class Alloc=allocator<iter_value_t<It>>>
deque(It,It,Alloc=Alloc())->deque<iter_value_t<It>,Alloc>;
template<ranges::input_range R,class Alloc=allocator<ranges::range_value_t<R>>>
deque(from_range_t,R&&,Alloc=Alloc())->deque<ranges::range_value_t<R>,Alloc>;
template<class T,class A>void swap(deque<T,A>& a,deque<T,A>& b)noexcept{a.swap(b);}
template<class T,class A>requires requires(const T& a){bool(a==a);}
bool operator==(const deque<T,A>& a,const deque<T,A>& b){
    if(a.size()!=b.size())return false;
    for(size_t i=0;i<a.size();++i)if(!(a[i]==b[i]))return false;return true;
}
template<class T,class A>requires three_way_comparable<T>
compare_three_way_result_t<T>operator<=>(const deque<T,A>& a,const deque<T,A>& b){
    using R=compare_three_way_result_t<T>;const size_t count=a.size()<b.size()?a.size():b.size();
    for(size_t i=0;i<count;++i){const auto order=a[i]<=>b[i];if(order!=0)return order;}
    return static_cast<R>(a.size()<=>b.size());
}
template<class T,class A,class U=T>typename deque<T,A>::size_type erase(deque<T,A>& sequence,const U& value){
    size_t removed=0;
    for(size_t i=0;i<sequence.size();)if(sequence[i]==value){sequence.erase(sequence.cbegin()+ptrdiff_t(i));++removed;}else ++i;
    return removed;
}
template<class T,class A,class Pred>typename deque<T,A>::size_type erase_if(deque<T,A>& sequence,Pred predicate){
    size_t removed=0;
    for(size_t i=0;i<sequence.size();)if(predicate(sequence[i])){sequence.erase(sequence.cbegin()+ptrdiff_t(i));++removed;}else ++i;
    return removed;
}
}
