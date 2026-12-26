// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_map.hpp>

namespace std {
// Finite selected node-owning ordered unique set; actual shared AVL link
// machinery and typed allocator guard, no dummy mapped value or flat
// relocation of keys. No multiset, node transfer or arbitrary allocator.
template<class Key,class Compare=less<Key>,class Allocator=allocator<Key>>
class set {
public:
    using key_type=Key;using value_type=Key;
    using key_compare=Compare;using value_compare=Compare;
    using allocator_type=Allocator;using size_type=size_t;using difference_type=ptrdiff_t;
    using reference=const Key&;using const_reference=const Key&;
    using pointer=const Key*;using const_pointer=const Key*;
private:
    static_assert(cx::rt::is_same<Allocator,allocator<Key>>::value,
                  "selected set requires actual std::allocator<Key>");
    using link=cx::rt::native_map_detail::link;
    struct node:link {
        const Key value;
        template<class K>explicit node(K&& key):link{nullptr,nullptr,nullptr,1},value(std::forward<K>(key)){}
    };
    link header_{nullptr,nullptr,nullptr,0};
    size_type size_=0;
    Compare compare_{};
    static node* typed(link* p)noexcept{return static_cast<node*>(p);}
    static const Key& element(link* p)noexcept{return typed(p)->value;}
    link* sentinel()const noexcept{return const_cast<link*>(&header_);}
    void take(set& other)noexcept{
        header_.left=other.header_.left;size_=other.size_;
        if(header_.left)header_.left->parent=&header_;
        other.header_.left=nullptr;other.size_=0;
    }
    struct spot{link* parent;link* existing;bool left;};
    spot locate(const Key& key)const{
        link* p=header_.left;link* parent=sentinel();bool left=true;unsigned steps=0;
        while(p){
            if(++steps>128)__builtin_trap();
            if(compare_(key,element(p))){parent=p;left=true;p=p->left;}
            else if(compare_(element(p),key)){parent=p;left=false;p=p->right;}
            else return {parent,p,left};
        }
        return {parent,nullptr,left};
    }
    template<class K>link* add(const spot& position,K&& key){
        static_assert(noexcept(cx::rt::declval<node&>().~node()),"selected set destruction must be nonthrowing");
        static_assert(alignof(node)<=16,"selected set node alignment exceeds allocator");
        if(size_==max_size())throw bad_array_new_length{};
        // Constructor rollback is the genuine shared linked raw guard.
        // No parent/child link or size is changed before full key lifetime.
        node* created=cx::detail::linked::create<node>(std::forward<K>(key));
        created->parent=position.parent;
        if(position.left)position.parent->left=created;else position.parent->right=created;
        ++size_;cx::rt::native_map_detail::rebalance(position.parent);
        return created;
    }
    link* bound(const Key& key,bool upper)const{
        link* p=header_.left;link* result=sentinel();unsigned steps=0;
        while(p){
            if(++steps>128)__builtin_trap();
            const bool candidate=upper?compare_(key,element(p)):!compare_(element(p),key);
            if(candidate){result=p;p=p->left;}else p=p->right;
        }
        return result;
    }
    class cursor {
        friend class set;
        link* position_=nullptr;
        explicit cursor(link* p)noexcept:position_(p){}
    public:
        using iterator_category=bidirectional_iterator_tag;using iterator_concept=bidirectional_iterator_tag;
        using value_type=Key;using difference_type=ptrdiff_t;
        using reference=const Key&;using pointer=const Key*;
        cursor()=default;
        reference operator*()const noexcept {
            if(!position_||!position_->height)__builtin_trap();return set::element(position_);
        }
        pointer operator->()const noexcept{return std::addressof(**this);}
        cursor& operator++()noexcept{position_=cx::rt::native_map_detail::successor(position_);return *this;}
        cursor operator++(int)noexcept{auto old=*this;++*this;return old;}
        cursor& operator--()noexcept{position_=cx::rt::native_map_detail::predecessor(position_);return *this;}
        cursor operator--(int)noexcept{auto old=*this;--*this;return old;}
        bool operator==(const cursor& other)const noexcept{return position_==other.position_;}
    };
public:
    using iterator=cursor;using const_iterator=cursor;
    set()=default;
    explicit set(const Compare& compare):compare_(compare){}
    set(initializer_list<Key> init,const Compare& compare=Compare()):compare_(compare){
        set staged(compare);staged.insert(init.begin(),init.end());take(staged);
    }
    template<class It>set(It first,It last,const Compare& compare=Compare()):compare_(compare){
        set staged(compare);staged.insert(first,last);take(staged);
    }
    set(const set& other):compare_(other.compare_){
        set staged(compare_);staged.insert(other.begin(),other.end());take(staged);
    }
    set(set&& other)noexcept(noexcept(Compare(std::move(other.compare_))))
        :compare_(std::move(other.compare_)){take(other);}
    ~set()noexcept{clear();}
    set& operator=(const set& other){
        static_assert(noexcept(cx::rt::declval<Compare&>()=cx::rt::declval<const Compare&>()),
                      "selected set requires nonthrowing comparator assignment");
        if(this!=&other){set staged(other);clear();compare_=staged.compare_;take(staged);}
        return *this;
    }
    set& operator=(set&& other)noexcept(noexcept(compare_=std::move(other.compare_))){
        static_assert(noexcept(compare_=std::move(other.compare_)),"selected set comparator move assignment must not throw");
        if(this!=&other){clear();compare_=std::move(other.compare_);take(other);}
        return *this;
    }
    set& operator=(initializer_list<Key> init){
        set staged(init,compare_);clear();take(staged);return *this;
    }
    allocator_type get_allocator()const noexcept{return {};}
    key_compare key_comp()const{return compare_;}
    value_compare value_comp()const{return compare_;}
    iterator begin()const noexcept{return iterator(header_.left?cx::rt::native_map_detail::minimum(header_.left):sentinel());}
    iterator end()const noexcept{return iterator(sentinel());}
    const_iterator cbegin()const noexcept{return begin();}
    const_iterator cend()const noexcept{return end();}
    bool empty()const noexcept{return size_==0;}
    size_type size()const noexcept{return size_;}
    size_type max_size()const noexcept{return cx::detail::linked::max_nodes<node>();}
    iterator find(const Key& key)const{auto s=locate(key);return iterator(s.existing?s.existing:sentinel());}
    size_type count(const Key& key)const{return locate(key).existing?1:0;}
    bool contains(const Key& key)const{return locate(key).existing!=nullptr;}
    iterator lower_bound(const Key& key)const{return iterator(bound(key,false));}
    iterator upper_bound(const Key& key)const{return iterator(bound(key,true));}
    pair<iterator,iterator> equal_range(const Key& key)const{return {lower_bound(key),upper_bound(key)};}
    pair<iterator,bool> insert(const Key& key){
        auto s=locate(key);if(s.existing)return {iterator(s.existing),false};
        return {iterator(add(s,key)),true};
    }
    pair<iterator,bool> insert(Key&& key){
        auto s=locate(key);if(s.existing)return {iterator(s.existing),false};
        return {iterator(add(s,std::move(key))),true};
    }
    template<class It>void insert(It first,It last){while(first!=last){insert(*first);++first;}}
    void insert(initializer_list<Key> init){insert(init.begin(),init.end());}
    template<class... Args>pair<iterator,bool> emplace(Args&&... args){
        Key staged(std::forward<Args>(args)...);return insert(std::move(staged));
    }
    iterator erase(const_iterator where)noexcept {
        link* p=where.position_;
        if(!p||!p->height)__builtin_trap();
        auto* q=p;unsigned steps=0;
        while(q->height){if(++steps>128)__builtin_trap();q=q->parent;}
        if(q!=sentinel())__builtin_trap();
        auto* next=cx::rt::native_map_detail::successor(p);
        cx::rt::native_map_detail::detach(p);--size_;cx::detail::linked::destroy(typed(p));
        return iterator(next);
    }
    iterator erase(const_iterator first,const_iterator last)noexcept{
        while(first!=last)first=erase(first);return last;
    }
    size_type erase(const Key& key){auto s=locate(key);if(!s.existing)return 0;erase(iterator(s.existing));return 1;}
    void clear()noexcept {
        link* p=header_.left;
        while(p){
            if(p->left){p=p->left;continue;}
            if(p->right){p=p->right;continue;}
            auto* parent=p->parent;
            cx::rt::native_map_detail::replace(p,nullptr);cx::detail::linked::destroy(typed(p));
            p=parent->height?parent:nullptr;
        }
        size_=0;
    }
    friend bool operator==(const set& a,const set& b){
        if(a.size()!=b.size())return false;
        auto i=a.begin(),j=b.begin();while(i!=a.end()){if(!(*i==*j))return false;++i;++j;}
        return true;
    }
    friend bool operator<(const set& a,const set& b){
        auto i=a.begin(),j=b.begin();
        while(i!=a.end()&&j!=b.end()){
            if(*i<*j)return true;if(*j<*i)return false;++i;++j;
        }
        return i==a.end()&&j!=b.end();
    }
};
}
