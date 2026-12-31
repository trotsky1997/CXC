// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/unordered_map.hpp is the freestanding owning container"
#endif
#ifndef _GLIBCXX_UNORDERED_MAP
#define _GLIBCXX_UNORDERED_MAP 1
#endif
#include "unordered_table.hpp"
#ifndef CX_NATIVE_SELECTED_UNORDERED
#include <tuple>
#endif
namespace cx::detail::unordered{
template<class Key,class T>struct map_key{
    const Key& operator()(const std::pair<const Key,T>& value)const noexcept{return value.first;}
};
}
namespace std{
#ifdef CX_NATIVE_SELECTED_UNORDERED
template<class Key,class T,class Hash=hash<Key>,class Equal=equal_to<Key>,
         class Allocator=allocator<pair<const Key,T>>>
class unordered_map:private cx::detail::unordered::table<Key,pair<const Key,T>,cx::detail::unordered::map_key<Key,T>,Hash,Equal,Allocator,true>{
    using base=cx::detail::unordered::table<Key,pair<const Key,T>,cx::detail::unordered::map_key<Key,T>,Hash,Equal,Allocator,true>;
public:
    using key_type=Key;using mapped_type=T;using value_type=pair<const Key,T>;
    using hasher=Hash;using key_equal=Equal;using allocator_type=Allocator;
    using size_type=size_t;using difference_type=ptrdiff_t;
    using reference=value_type&;using const_reference=const value_type&;
    using pointer=value_type*;using const_pointer=const value_type*;
    using iterator=typename base::iterator;using const_iterator=typename base::const_iterator;
    unordered_map()=default;
    explicit unordered_map(size_type count,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(count,hash,equal,a){}
    unordered_map(initializer_list<value_type> values,size_type count=0,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(count,hash,equal,a){insert(values.begin(),values.end());}
    unordered_map(const unordered_map&)=default;
    unordered_map(unordered_map&&)=default;
    unordered_map& operator=(const unordered_map&)=default;
    unordered_map& operator=(unordered_map&&)=default;
    using base::begin;using base::end;using base::cbegin;using base::cend;
    using base::empty;using base::size;using base::max_size;using base::get_allocator;
    using base::hash_function;using base::key_eq;
    using base::bucket_count;using base::max_bucket_count;using base::bucket;using base::bucket_size;
    using base::rehash;using base::reserve;using base::clear;
    iterator find(const Key& key){return base::find(key);}
    const_iterator find(const Key& key)const{return base::find(key);}
    bool contains(const Key& key)const{return base::contains(key);}
    size_type count(const Key& key)const{return base::count(key);}
    template<class K,class V>pair<iterator,bool> emplace(K&& key,V&& value){
        return base::emplace_key(key,std::forward<K>(key),std::forward<V>(value));
    }
    // Construct the actual pair<const Key,T> first. Its converted key
    // drives both equality and hashing, even for a differing source key.
    template<class K,class V>pair<iterator,bool> emplace(const pair<K,V>& value){
        return base::emplace(value);
    }
    template<class K,class V>pair<iterator,bool> emplace(pair<K,V>&& value){
        return base::emplace(std::move(value));
    }
    template<class K>pair<iterator,bool> try_emplace(K&& key){
        return base::emplace_key(key,cx::rt::pair_detail::default_mapped_t{},std::forward<K>(key));
    }
    template<class K,class V>pair<iterator,bool> try_emplace(K&& key,V&& value){
        return emplace(std::forward<K>(key),std::forward<V>(value));
    }
    // The table hashes and probes before forwarding any argument.
    // A duplicate never moves the key or constructs a mapped object.
    template<class... Args> requires (sizeof...(Args)>1 && __is_constructible(T,Args&&...))
    pair<iterator,bool> try_emplace(const Key& key,Args&&... args) {
        return base::emplace_key(key,cx::rt::pair_detail::mapped_args_t{},key,std::forward<Args>(args)...);
    }
    template<class... Args> requires (sizeof...(Args)>1 && __is_constructible(T,Args&&...))
    pair<iterator,bool> try_emplace(Key&& key,Args&&... args) {
        return base::emplace_key(key,cx::rt::pair_detail::mapped_args_t{},std::move(key),std::forward<Args>(args)...);
    }
    // Only transfer the mapped value on a successful insert or an
    // assignment. A duplicate retains its existing node and const key.
    template<class M> pair<iterator,bool> insert_or_assign(const Key& key,M&& value){
        auto result=try_emplace(key,std::forward<M>(value));
        if(!result.second)result.first->second=std::forward<M>(value);
        return result;
    }
    template<class M> pair<iterator,bool> insert_or_assign(Key&& key,M&& value){
        auto result=try_emplace(std::move(key),std::forward<M>(value));
        if(!result.second)result.first->second=std::forward<M>(value);
        return result;
    }
    pair<iterator,bool> insert(const value_type& value){return emplace(value.first,value.second);}
    pair<iterator,bool> insert(value_type&& value){return emplace(value.first,std::move(value.second));}
    template<class It>void insert(It first,It last){while(first!=last){insert(*first);++first;}}
    T& at(const Key& key){
        auto found=find(key);
        if(found==end())throw out_of_range("selected unordered map key not found");
        return found->second;
    }
    const T& at(const Key& key)const{
        auto found=find(key);
        if(found==end())throw out_of_range("selected unordered map key not found");
        return found->second;
    }
    T& operator[](const Key& key){return try_emplace(key).first->second;}
    T& operator[](Key&& key){return try_emplace(std::move(key)).first->second;}
    iterator erase(iterator where)noexcept{return base::erase(const_iterator(where));}
    iterator erase(const_iterator where)noexcept{return base::erase(where);}
    iterator erase(const_iterator first,const_iterator last)noexcept{return base::erase(first,last);}
    size_type erase(const Key& key){return base::erase_key(key);}
    void swap(unordered_map& other)noexcept{base::swap(other);}
};
template<class K,class T,class H,class E,class A>
void swap(unordered_map<K,T,H,E,A>& a,unordered_map<K,T,H,E,A>& b)noexcept{a.swap(b);}
#else
template<class Key,class T,class Hash=hash<Key>,class Equal=equal_to<Key>,
         class Allocator=allocator<pair<const Key,T>>>
class unordered_map:private cx::detail::unordered::table<Key,pair<const Key,T>,
    cx::detail::unordered::map_key<Key,T>,Hash,Equal,Allocator,true>{
    using base=cx::detail::unordered::table<Key,pair<const Key,T>,cx::detail::unordered::map_key<Key,T>,Hash,Equal,Allocator,true>;
public:
    using key_type=Key;using mapped_type=T;using value_type=pair<const Key,T>;
    using hasher=Hash;using key_equal=Equal;using allocator_type=Allocator;
    using size_type=size_t;using difference_type=ptrdiff_t;
    using reference=value_type&;using const_reference=const value_type&;
    using pointer=value_type*;using const_pointer=const value_type*;
    using iterator=typename base::iterator;using const_iterator=typename base::const_iterator;
    using local_iterator=typename base::local_iterator;using const_local_iterator=typename base::const_local_iterator;
    using base::base;
    unordered_map()=default;
    unordered_map(const unordered_map&)=default;
    unordered_map(unordered_map&&)=default;
    unordered_map& operator=(const unordered_map&)=default;
    unordered_map& operator=(unordered_map&&)=default;
    unordered_map(const unordered_map& other,const Allocator& a):base(static_cast<const base&>(other),a){}
    unordered_map(unordered_map&& other,const Allocator& a):base(std::move(static_cast<base&>(other)),a){}
    template<input_iterator It,sentinel_for<It> End>
    unordered_map(It first,End last,size_t buckets=0,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(buckets,hash,equal,a){insert(first,last);}
    unordered_map(initializer_list<value_type> values,size_t buckets=0,const Hash& hash=Hash(),
                  const Equal& equal=Equal(),const Allocator& a=Allocator()):base(buckets,hash,equal,a){insert(values);}
    template<ranges::input_range R>
    unordered_map(from_range_t,R&& values,size_t buckets=0,const Hash& hash=Hash(),const Equal& equal=Equal(),const Allocator& a=Allocator())
        :base(buckets,hash,equal,a){insert_range(std::forward<R>(values));}
    unordered_map& operator=(initializer_list<value_type> values){
        unordered_map temporary(base::bucket_count(),base::hash_function(),base::key_eq(),base::get_allocator());
        temporary.max_load_factor(base::max_load_factor());temporary.insert(values);swap(temporary);return *this;
    }
    using base::begin;using base::end;using base::cbegin;using base::cend;
    using base::empty;using base::size;using base::max_size;using base::get_allocator;
    using base::hash_function;using base::key_eq;
    using base::bucket_count;using base::max_bucket_count;using base::bucket;using base::bucket_size;
    using base::load_factor;using base::max_load_factor;using base::rehash;using base::reserve;using base::clear;
    using base::emplace;
    template<class... A>iterator emplace_hint(const_iterator,A&&... a){return emplace(std::forward<A>(a)...).first;}
    pair<iterator,bool> insert(const value_type& value){return emplace(value);}
    pair<iterator,bool> insert(value_type&& value){return emplace(std::move(value));}
    template<class P>requires is_constructible_v<value_type,P>
    pair<iterator,bool> insert(P&& value){return emplace(std::forward<P>(value));}
    iterator insert(const_iterator,const value_type& value){return insert(value).first;}
    iterator insert(const_iterator,value_type&& value){return insert(std::move(value)).first;}
    template<class P>requires is_constructible_v<value_type,P>
    iterator insert(const_iterator,P&& value){return insert(std::forward<P>(value)).first;}
    template<input_iterator It,sentinel_for<It> End>void insert(It first,End last){for(;first!=last;++first)emplace(*first);}
    void insert(initializer_list<value_type> values){insert(values.begin(),values.end());}
    template<ranges::input_range R>void insert_range(R&& values){for(auto&& value:values)emplace(std::forward<decltype(value)>(value));}
    template<class... A>pair<iterator,bool> try_emplace(const Key& key,A&&... a){
        return base::emplace_key(key,piecewise_construct,forward_as_tuple(key),forward_as_tuple(std::forward<A>(a)...));
    }
    template<class... A>pair<iterator,bool> try_emplace(Key&& key,A&&... a){
        return base::emplace_key(key,piecewise_construct,forward_as_tuple(std::move(key)),forward_as_tuple(std::forward<A>(a)...));
    }
    template<class... A>iterator try_emplace(const_iterator,const Key& key,A&&... a){return try_emplace(key,std::forward<A>(a)...).first;}
    template<class... A>iterator try_emplace(const_iterator,Key&& key,A&&... a){return try_emplace(std::move(key),std::forward<A>(a)...).first;}
    template<class M>pair<iterator,bool> insert_or_assign(const Key& key,M&& value){
        auto found=find(key);if(found!=end()){found->second=std::forward<M>(value);return {found,false};}
        return try_emplace(key,std::forward<M>(value));
    }
    template<class M>pair<iterator,bool> insert_or_assign(Key&& key,M&& value){
        auto found=find(key);if(found!=end()){found->second=std::forward<M>(value);return {found,false};}
        return try_emplace(std::move(key),std::forward<M>(value));
    }
    template<class M>iterator insert_or_assign(const_iterator,const Key& key,M&& value){return insert_or_assign(key,std::forward<M>(value)).first;}
    template<class M>iterator insert_or_assign(const_iterator,Key&& key,M&& value){return insert_or_assign(std::move(key),std::forward<M>(value)).first;}
    T& operator[](const Key& key){return try_emplace(key).first->second;}
    T& operator[](Key&& key){return try_emplace(std::move(key)).first->second;}
    T& at(const Key& key){auto found=find(key);if(found==end())__builtin_trap();return found->second;}
    const T& at(const Key& key)const{auto found=find(key);if(found==end())__builtin_trap();return found->second;}
    iterator find(const Key& key){return base::find(key);}
    const_iterator find(const Key& key)const{return base::find(key);}
    bool contains(const Key& key)const{return base::contains(key);}
    size_t count(const Key& key)const{return base::count(key);}
    pair<iterator,iterator> equal_range(const Key& key){return base::equal_range(key);}
    pair<const_iterator,const_iterator> equal_range(const Key& key)const{return base::equal_range(key);}
#define CX_UNORDERED_LOOKUP(name) \
    template<class K>requires(cx::detail::unordered::transparent_lookup<Hash,Equal,Key,K> && !is_same_v<remove_cvref_t<K>,Key>) \
    auto name(const K& key){return base::name(key);} \
    template<class K>requires(cx::detail::unordered::transparent_lookup<Hash,Equal,Key,K> && !is_same_v<remove_cvref_t<K>,Key>) \
    auto name(const K& key)const{return base::name(key);}
    CX_UNORDERED_LOOKUP(find)
    CX_UNORDERED_LOOKUP(contains)
    CX_UNORDERED_LOOKUP(count)
    CX_UNORDERED_LOOKUP(equal_range)
#undef CX_UNORDERED_LOOKUP
    iterator erase(const_iterator where)noexcept{return base::erase(where);}
    iterator erase(const_iterator first,const_iterator last)noexcept{return base::erase(first,last);}
    size_t erase(const Key& key){return base::erase_key(key);}
    template<class K>requires(cx::detail::unordered::transparent_lookup<Hash,Equal,Key,K> &&
        !is_same_v<remove_cvref_t<K>,Key> && !is_convertible_v<K,iterator> && !is_convertible_v<K,const_iterator>)
    size_t erase(const K& key){return base::erase_key(key);}
    void swap(unordered_map& other)noexcept(noexcept(declval<base&>().swap(declval<base&>()))){base::swap(other);}
};
template<input_iterator It,class V=iter_value_t<It>,class K=remove_const_t<typename V::first_type>,class T=typename V::second_type,
         class H=hash<K>,class E=equal_to<K>,class A=allocator<pair<const K,T>>>
unordered_map(It,It,size_t=0,H=H(),E=E(),A=A())->unordered_map<K,T,H,E,A>;
template<class K,class T,class H=hash<remove_const_t<K>>,class E=equal_to<remove_const_t<K>>,
         class A=allocator<pair<const remove_const_t<K>,T>>>
unordered_map(initializer_list<pair<K,T>>,size_t=0,H=H(),E=E(),A=A())->unordered_map<remove_const_t<K>,T,H,E,A>;
template<class K,class T,class H,class E,class A>void swap(unordered_map<K,T,H,E,A>& a,unordered_map<K,T,H,E,A>& b)
    noexcept(noexcept(a.swap(b))){a.swap(b);}
template<class K,class T,class H,class E,class A>requires requires(const pair<const K,T>& a){bool(a==a);}
bool operator==(const unordered_map<K,T,H,E,A>& a,const unordered_map<K,T,H,E,A>& b){
    if(a.size()!=b.size())return false;
    for(const auto& value:a){auto found=b.find(value.first);if(found==b.end() || !(*found==value))return false;}return true;
}
template<class K,class T,class H,class E,class A,class Pred>
typename unordered_map<K,T,H,E,A>::size_type erase_if(unordered_map<K,T,H,E,A>& values,Pred predicate){
    size_t erased=0;for(auto it=values.begin();it!=values.end();)if(predicate(*it)){it=values.erase(it);++erased;}else ++it;return erased;
}
#endif
}
