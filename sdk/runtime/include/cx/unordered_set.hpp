// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/unordered_set.hpp is the freestanding owning container"
#endif
#ifndef _GLIBCXX_UNORDERED_SET
#define _GLIBCXX_UNORDERED_SET 1
#endif
#include "unordered_table.hpp"
namespace cx::detail::unordered{
template<class Key>struct set_key{const Key& operator()(const Key& value)const noexcept{return value;}};
}
namespace std{
#ifdef CX_NATIVE_SELECTED_UNORDERED
template<class Key,class Hash=hash<Key>,class Equal=equal_to<Key>,class Allocator=allocator<Key>>
class unordered_set:private cx::detail::unordered::table<Key,Key,cx::detail::unordered::set_key<Key>,Hash,Equal,Allocator,false>{
    using base=cx::detail::unordered::table<Key,Key,cx::detail::unordered::set_key<Key>,Hash,Equal,Allocator,false>;
public:
    using key_type=Key;using value_type=Key;using hasher=Hash;using key_equal=Equal;using allocator_type=Allocator;
    using size_type=size_t;using difference_type=ptrdiff_t;
    using reference=const Key&;using const_reference=const Key&;using pointer=const Key*;using const_pointer=const Key*;
    using iterator=typename base::iterator;using const_iterator=typename base::const_iterator;
    unordered_set()=default;
    explicit unordered_set(size_type count,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(count,hash,equal,a){}
    template<class It> requires requires(It i){*i;++i;}
    unordered_set(It first,It last,size_type count=0,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(count,hash,equal,a){insert(first,last);}
    unordered_set(initializer_list<Key> values,size_type count=0,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(count,hash,equal,a){insert(values.begin(),values.end());}
    unordered_set(const unordered_set&)=default;
    unordered_set(unordered_set&&)=default;
    unordered_set& operator=(const unordered_set&)=default;
    unordered_set& operator=(unordered_set&&)=default;
    using base::begin;using base::end;using base::cbegin;using base::cend;
    using base::empty;using base::size;using base::max_size;using base::get_allocator;
    using base::hash_function;using base::key_eq;
    using base::bucket_count;using base::max_bucket_count;using base::bucket;using base::bucket_size;
    using base::rehash;using base::reserve;using base::clear;
    iterator find(const Key& key){return base::find(key);}
    const_iterator find(const Key& key)const{return base::find(key);}
    bool contains(const Key& key)const{return base::contains(key);}
    size_type count(const Key& key)const{return base::count(key);}
    pair<iterator,bool> insert(const Key& value){return base::emplace_key(value,value);}
    pair<iterator,bool> insert(Key&& value){return base::emplace_key(value,std::move(value));}
    // Construct directly in the guarded node. Explicit key constructors
    // (such as string from string_view) must participate in emplace.
    using base::emplace;
    template<class It>void insert(It first,It last){while(first!=last){insert(*first);++first;}}
    iterator erase(const_iterator where)noexcept{return base::erase(where);}
    iterator erase(const_iterator first,const_iterator last)noexcept{return base::erase(first,last);}
    size_type erase(const Key& key){return base::erase_key(key);}
    friend bool operator==(const unordered_set& a,const unordered_set& b) {
        if(a.size()!=b.size())return false;
        for(const auto& key:a) {
            auto found=b.find(key);
            if(found==b.end()||!(key==*found))return false;
        }
        return true;
    }
};
#else
template<class Key,class Hash=hash<Key>,class Equal=equal_to<Key>,class Allocator=allocator<Key>>
class unordered_set:private cx::detail::unordered::table<Key,Key,cx::detail::unordered::set_key<Key>,Hash,Equal,Allocator,false>{
    using base=cx::detail::unordered::table<Key,Key,cx::detail::unordered::set_key<Key>,Hash,Equal,Allocator,false>;
public:
    using key_type=Key;using value_type=Key;using hasher=Hash;using key_equal=Equal;using allocator_type=Allocator;
    using size_type=size_t;using difference_type=ptrdiff_t;
    using reference=const Key&;using const_reference=const Key&;using pointer=const Key*;using const_pointer=const Key*;
    using iterator=typename base::iterator;using const_iterator=typename base::const_iterator;
    using local_iterator=typename base::local_iterator;using const_local_iterator=typename base::const_local_iterator;
    using base::base;
    unordered_set()=default;
    unordered_set(const unordered_set&)=default;
    unordered_set(unordered_set&&)=default;
    unordered_set& operator=(const unordered_set&)=default;
    unordered_set& operator=(unordered_set&&)=default;
    unordered_set(const unordered_set& other,const Allocator& a):base(static_cast<const base&>(other),a){}
    unordered_set(unordered_set&& other,const Allocator& a):base(std::move(static_cast<base&>(other)),a){}
    template<input_iterator It,sentinel_for<It> End>
    unordered_set(It first,End last,size_t buckets=0,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(buckets,hash,equal,a){insert(first,last);}
    unordered_set(initializer_list<Key> values,size_t buckets=0,const Hash& hash=Hash(),
                  const Equal& equal=Equal(),const Allocator& a=Allocator()):base(buckets,hash,equal,a){insert(values);}
    template<ranges::input_range R>
    unordered_set(from_range_t,R&& values,size_t buckets=0,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(buckets,hash,equal,a){insert_range(std::forward<R>(values));}
    unordered_set& operator=(initializer_list<Key> values){
        unordered_set temporary(base::bucket_count(),base::hash_function(),base::key_eq(),base::get_allocator());
        temporary.max_load_factor(base::max_load_factor());temporary.insert(values);swap(temporary);return *this;
    }
    using base::begin;using base::end;using base::cbegin;using base::cend;
    using base::empty;using base::size;using base::max_size;using base::get_allocator;
    using base::hash_function;using base::key_eq;
    using base::bucket_count;using base::max_bucket_count;using base::bucket;using base::bucket_size;
    using base::load_factor;using base::max_load_factor;using base::rehash;using base::reserve;using base::clear;
    using base::emplace;
    template<class... A>iterator emplace_hint(const_iterator,A&&... a){return emplace(std::forward<A>(a)...).first;}
    pair<iterator,bool> insert(const Key& key){return emplace(key);}
    pair<iterator,bool> insert(Key&& key){return emplace(std::move(key));}
    iterator insert(const_iterator,const Key& key){return insert(key).first;}
    iterator insert(const_iterator,Key&& key){return insert(std::move(key)).first;}
    template<input_iterator It,sentinel_for<It> End>void insert(It first,End last){for(;first!=last;++first)emplace(*first);}
    void insert(initializer_list<Key> values){insert(values.begin(),values.end());}
    template<ranges::input_range R>void insert_range(R&& values){for(auto&& value:values)emplace(std::forward<decltype(value)>(value));}
    iterator find(const Key& key){return base::find(key);}
    const_iterator find(const Key& key)const{return base::find(key);}
    bool contains(const Key& key)const{return base::contains(key);}
    size_t count(const Key& key)const{return base::count(key);}
    pair<iterator,iterator> equal_range(const Key& key){return base::equal_range(key);}
    pair<const_iterator,const_iterator> equal_range(const Key& key)const{return base::equal_range(key);}
#define CX_UNORDERED_SET_LOOKUP(name) \
    template<class K>requires(cx::detail::unordered::transparent_lookup<Hash,Equal,Key,K> && !is_same_v<remove_cvref_t<K>,Key>) \
    auto name(const K& key){return base::name(key);} \
    template<class K>requires(cx::detail::unordered::transparent_lookup<Hash,Equal,Key,K> && !is_same_v<remove_cvref_t<K>,Key>) \
    auto name(const K& key)const{return base::name(key);}
    CX_UNORDERED_SET_LOOKUP(find)
    CX_UNORDERED_SET_LOOKUP(contains)
    CX_UNORDERED_SET_LOOKUP(count)
    CX_UNORDERED_SET_LOOKUP(equal_range)
#undef CX_UNORDERED_SET_LOOKUP
    iterator erase(const_iterator where)noexcept{return base::erase(where);}
    iterator erase(const_iterator first,const_iterator last)noexcept{return base::erase(first,last);}
    size_t erase(const Key& key){return base::erase_key(key);}
    template<class K>requires(cx::detail::unordered::transparent_lookup<Hash,Equal,Key,K> &&
        !is_same_v<remove_cvref_t<K>,Key> && !is_convertible_v<K,iterator>)
    size_t erase(const K& key){return base::erase_key(key);}
    void swap(unordered_set& other)noexcept(noexcept(declval<base&>().swap(declval<base&>()))){base::swap(other);}
};
template<input_iterator It,class K=iter_value_t<It>,class H=hash<K>,class E=equal_to<K>,class A=allocator<K>>
unordered_set(It,It,size_t=0,H=H(),E=E(),A=A())->unordered_set<K,H,E,A>;
template<class K,class H=hash<K>,class E=equal_to<K>,class A=allocator<K>>
unordered_set(initializer_list<K>,size_t=0,H=H(),E=E(),A=A())->unordered_set<K,H,E,A>;
template<class K,class H,class E,class A>void swap(unordered_set<K,H,E,A>& a,unordered_set<K,H,E,A>& b)
    noexcept(noexcept(a.swap(b))){a.swap(b);}
template<class K,class H,class E,class A>requires requires(const K& key){bool(key==key);}
bool operator==(const unordered_set<K,H,E,A>& a,const unordered_set<K,H,E,A>& b){
    if(a.size()!=b.size())return false;
    for(const auto& key:a){auto found=b.find(key);if(found==b.end() || !(*found==key))return false;}return true;
}
template<class K,class H,class E,class A,class Pred>
typename unordered_set<K,H,E,A>::size_type erase_if(unordered_set<K,H,E,A>& values,Pred predicate){
    size_t erased=0;for(auto it=values.begin();it!=values.end();)if(predicate(*it)){it=values.erase(it);++erased;}else ++it;return erased;
}
#endif
}
