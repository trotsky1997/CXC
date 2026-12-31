// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native map requires -ffreestanding"
#endif
#define CX_NATIVE_SELECTED_MAP 1
#include <cx/linked_container.hpp>
#undef CX_NATIVE_SELECTED_MAP
#include <functional>
#include <initializer_list>
#include <cx/native_stdexcept_abi.hpp>

// Non-template ordered node links, shared by each actual typed map.
// Header has height zero and left=root. Real nodes have heights >=1.
// No recursive walks, value relocation, or dynamic scratch.
namespace cx::rt::native_map_detail {
struct link { link* parent; link* left; link* right; int height; };
inline int height(const link* p) noexcept {return p?p->height:0;}
inline void update(link* p) noexcept {
    int l=height(p->left),r=height(p->right);p->height=(l>r?l:r)+1;
}
inline void replace(link* old,link* next) noexcept {
    auto* parent=old->parent;
    if(parent->left==old)parent->left=next;
    else if(parent->right==old)parent->right=next;
    else __builtin_trap();
    if(next)next->parent=parent;
}
inline link* rotate_left(link* p) noexcept {
    auto* q=p->right;replace(p,q);p->right=q->left;
    if(p->right)p->right->parent=p;
    q->left=p;p->parent=q;update(p);update(q);return q;
}
inline link* rotate_right(link* p) noexcept {
    auto* q=p->left;replace(p,q);p->left=q->right;
    if(p->left)p->left->parent=p;
    q->right=p;p->parent=q;update(p);update(q);return q;
}
inline void rebalance(link* p) noexcept {
    unsigned steps=0;
    while(p&&p->height){
        if(++steps>128)__builtin_trap();
        update(p);
        int balance=height(p->left)-height(p->right);
        if(balance>1){
            if(height(p->left->right)>height(p->left->left))rotate_left(p->left);
            p=rotate_right(p);
        }else if(balance< -1){
            if(height(p->right->left)>height(p->right->right))rotate_right(p->right);
            p=rotate_left(p);
        }
        p=p->parent;
    }
}
inline link* minimum(link* p) noexcept {while(p->left)p=p->left;return p;}
inline link* maximum(link* p) noexcept {while(p->right)p=p->right;return p;}
inline link* successor(link* p) noexcept {
    if(!p||!p->height)__builtin_trap();
    if(p->right)return minimum(p->right);
    auto* q=p->parent;
    while(q->height&&p==q->right){p=q;q=q->parent;}
    return q;
}
inline link* predecessor(link* p) noexcept {
    if(!p)__builtin_trap();
    if(!p->height){if(!p->left)__builtin_trap();return maximum(p->left);}
    if(p->left)return maximum(p->left);
    auto* q=p->parent;
    while(q->height&&p==q->left){p=q;q=q->parent;}
    if(!q->height)__builtin_trap();
    return q;
}
// A valid hint names the successor of a new key. Check the adjacent
// interval before attaching a node. Duplicates and misplaced hints
// return to the regular comparator-based lookup.
template<class Before,class After>
link* hinted_parent(link* header,link* hint,bool& left,Before before,After after) {
    if(!hint)__builtin_trap();
    auto* root=hint;unsigned steps=0;
    while(root->height){if(++steps>128)__builtin_trap();root=root->parent;}
    if(root!=header)__builtin_trap();
    if(!header->left){left=true;return header;}
    if(hint==header || hint->left) {
        if(hint!=header&&!before(hint))return nullptr;
        auto* prev=maximum(hint->left);
        left=false;
        return after(prev)?prev:nullptr;
    }
    if(!before(hint))return nullptr;
    auto* p=hint;
    while(p->parent!=header&&p==p->parent->left)p=p->parent;
    left=true;
    return p->parent==header||after(p->parent)?hint:nullptr;
}
inline void detach(link* p) noexcept {
    // Two-child deletion transplants the actual successor node.
    // No writing to const keys; all other element addresses survive.
    link* from=p->parent;
    if(!p->left||!p->right)replace(p,p->left?p->left:p->right);
    else {
        link* next=minimum(p->right);
        if(next->parent!=p){
            from=next->parent;replace(next,next->right);
            next->right=p->right;next->right->parent=next;
        }else from=next;
        replace(p,next);
        next->left=p->left;next->left->parent=next;update(next);
    }
    rebalance(from);
}
} // namespace cx::rt::native_map_detail

namespace std {
template<class Key,class T,class Compare,class Allocator> class multimap;
template<class Key,class T,class Compare=less<Key>,
         class Allocator=allocator<pair<const Key,T>>>
class map {
public:
    using key_type=Key;using mapped_type=T;using value_type=pair<const Key,T>;
    using key_compare=Compare;using allocator_type=Allocator;
    using size_type=size_t;using difference_type=ptrdiff_t;
    using reference=value_type&;using const_reference=const value_type&;
    using pointer=value_type*;using const_pointer=const value_type*;
private:
    static_assert(cx::rt::is_same<Allocator,allocator<value_type>>::value,
                  "selected map requires actual std::allocator<value_type>");
    using link=cx::rt::native_map_detail::link;
    struct node:link {
        value_type value;
        template<class K,class V> node(K&& k,V&& v)
            :link{nullptr,nullptr,nullptr,1},value{std::forward<K>(k),std::forward<V>(v)} {}
        template<class K,class... Args> requires (sizeof...(Args)>1)
        node(K&& k,Args&&... args)
            :link{nullptr,nullptr,nullptr,1},
             value(cx::rt::pair_detail::mapped_args_t{},std::forward<K>(k),std::forward<Args>(args)...) {}
        template<class K> explicit node(K&& k)
            :link{nullptr,nullptr,nullptr,1}, value(cx::rt::pair_detail::default_mapped_t{},std::forward<K>(k)) {}
    };
    link header_{nullptr,nullptr,nullptr,0};
    size_type size_=0;
    Compare compare_{};
    static node* typed(link* p) noexcept {return static_cast<node*>(p);}
    static value_type& element(link* p) noexcept {return typed(p)->value;}
    link* sentinel() const noexcept {return const_cast<link*>(&header_);}
    void take(map& other) noexcept {
        header_.left=other.header_.left;size_=other.size_;
        if(header_.left)header_.left->parent=&header_;
        other.header_.left=nullptr;other.size_=0;
    }
    struct spot {link* parent;link* existing;bool left;};
    template<class K> spot locate(const K& key) const {
        link* p=header_.left;link* parent=sentinel();bool left=true;unsigned steps=0;
        while(p){
            if(++steps>128)__builtin_trap();
            if(compare_(key,element(p).first)) {parent=p;left=true;p=p->left;}
            else if(compare_(element(p).first,key)){parent=p;left=false;p=p->right;}
            else return {parent,p,left};
        }
        return {parent,nullptr,left};
    }
    link* bound(const Key& key,bool upper)const {
        link* p=header_.left;link* result=sentinel();unsigned steps=0;
        while(p) {
            if(++steps>128)__builtin_trap();
            const auto& current=element(p).first;
            if(upper?compare_(key,current):!compare_(current,key)){
                result=p;
                p=p->left;
            }else p=p->right;
        }
        return result;
    }
    template<class... Args> node* create_node(Args&&... args) {
        static_assert(noexcept(cx::rt::declval<node&>().~node()),"selected map destruction must be nonthrowing");
        static_assert(alignof(node)<=16,"selected node alignment exceeds actual allocation provider");
        if(size_==max_size())throw bad_array_new_length{};
        // Actual raw guard in shared linked core. Not attached until the
        // full key/value lifetime starts successfully.
        return cx::detail::linked::create<node>(std::forward<Args>(args)...);
    }
    link* attach(const spot& position,node* created) noexcept {
        created->parent=position.parent;
        if(position.left)position.parent->left=created;
        else position.parent->right=created;
        ++size_;cx::rt::native_map_detail::rebalance(position.parent);
        return created;
    }
    template<class... Args> link* add(const spot& position,Args&&... args) {
        return attach(position,create_node(std::forward<Args>(args)...));
    }
    spot insertion_point(link* hint,const Key& key) const {
        if(hint) {
            bool left=false;
            auto* parent=cx::rt::native_map_detail::hinted_parent(sentinel(),hint,left,
                [&](link* p){return compare_(key,element(p).first);},
                [&](link* p){return compare_(element(p).first,key);});
            if(parent)return {parent,nullptr,left};
        }
        return locate(key);
    }
    template<bool ReadOnly> class cursor {
        friend class map;
        template<bool> friend class cursor;
        link* position_=nullptr;
        explicit cursor(link* p) noexcept:position_(p){}
    public:
        using iterator_category=bidirectional_iterator_tag;
        using iterator_concept=bidirectional_iterator_tag;
        using value_type=pair<const Key,T>;using difference_type=ptrdiff_t;
        using reference=conditional_t<ReadOnly,const value_type&,value_type&>;
        using pointer=conditional_t<ReadOnly,const value_type*,value_type*>;
        cursor()=default;
        template<bool Other> requires(ReadOnly&&!Other)
        cursor(const cursor<Other>& x) noexcept:position_(x.position_){}
        reference operator*()const noexcept{
            if(!position_||!position_->height)__builtin_trap();
            return map::element(position_);
        }
        pointer operator->()const noexcept{return std::addressof(**this);}
        cursor& operator++()noexcept{position_=cx::rt::native_map_detail::successor(position_);return *this;}
        cursor operator++(int)noexcept{auto old=*this;++*this;return old;}
        cursor& operator--()noexcept{position_=cx::rt::native_map_detail::predecessor(position_);return *this;}
        cursor operator--(int)noexcept{auto old=*this;--*this;return old;}
        template<bool O> bool operator==(const cursor<O>& x)const noexcept{return position_==x.position_;}
    };
public:
    using iterator=cursor<false>;using const_iterator=cursor<true>;
private:
    template<class,class,class,class> friend class multimap;
    template<class K,class V> pair<iterator,bool> emplace_at(link* hint,K&& key,V&& mapped) {
        if constexpr(cx::rt::is_same<remove_cvref_t<K>,Key>::value) {
            auto s=insertion_point(hint,key);
            if(s.existing)return {iterator(s.existing),false};
            return {iterator(add(s,std::forward<K>(key),std::forward<V>(mapped))),true};
        } else {
            // pair may explicitly construct a key from a different type.
            // Compare the actual stored key once constructed, without
            // requiring a second conversion or a movable key.
            struct guard {
                node* current;
                ~guard() noexcept{if(current)cx::detail::linked::destroy(current);}
            } candidate{create_node(std::forward<K>(key),std::forward<V>(mapped))};
            auto s=insertion_point(hint,candidate.current->value.first);
            if(s.existing)return {iterator(s.existing),false};
            auto* created=attach(s,candidate.current);
            candidate.current=nullptr;
            return {iterator(created),true};
        }
    }
    template<class K,class V> iterator insert_equivalent(K&& key,V&& value) {
        // Insert immediately before the strict upper bound. A rotation
        // preserves the in-order sequence, including equivalent keys.
        auto* after=bound(key,true);
        const bool left=!after->left;
        auto* parent=left?after:cx::rt::native_map_detail::maximum(after->left);
        return iterator(add(spot{parent,nullptr,left},std::forward<K>(key),std::forward<V>(value)));
    }
public:
    map()=default;
    explicit map(const Compare& compare):compare_(compare){}
    map(initializer_list<value_type> init,const Compare& compare=Compare()):compare_(compare){
        map staged(compare);for(const auto& value:init)staged.insert(value);take(staged);
    }
    // Use the same converted value and duplicate-key rules as range
    // insertion. Keep partial nodes in a complete owner during unwinding.
    template<class It>
    requires requires(It first,It last) { ++first; first != last; } &&
             __is_convertible(decltype(*cx::rt::declval<It&>()),value_type)
    map(It first,It last,const Compare& compare=Compare()):compare_(compare){
        map staged(compare_);
        staged.insert(first,last);
        take(staged);
    }
    map(const map& other):compare_(other.compare_){
        map staged(compare_);for(auto i=other.begin();i!=other.end();++i)staged.insert(*i);
        take(staged);
    }
    map(map&& other) noexcept(noexcept(Compare(std::move(other.compare_))))
        :compare_(std::move(other.compare_)){take(other);}
    ~map() noexcept{clear();}
    map& operator=(const map& other){
        static_assert(noexcept(cx::rt::declval<Compare&>()=cx::rt::declval<const Compare&>()),
                      "selected map assignment needs nonthrowing comparator assignment");
        if(this!=&other){map staged(other);clear();compare_=staged.compare_;take(staged);}
        return *this;
    }
    map& operator=(map&& other) noexcept(noexcept(compare_=std::move(other.compare_))){
        static_assert(noexcept(compare_=std::move(other.compare_)),"selected map move assignment needs nonthrowing comparator assignment");
        if(this!=&other){clear();compare_=std::move(other.compare_);take(other);}
        return *this;
    }
    allocator_type get_allocator()const noexcept{return {};}
    key_compare key_comp()const{return compare_;}
    iterator begin()noexcept{return iterator(header_.left?cx::rt::native_map_detail::minimum(header_.left):sentinel());}
    const_iterator begin()const noexcept{return const_iterator(header_.left?cx::rt::native_map_detail::minimum(header_.left):sentinel());}
    const_iterator cbegin()const noexcept{return begin();}
    iterator end()noexcept{return iterator(sentinel());}
    const_iterator end()const noexcept{return const_iterator(sentinel());}
    const_iterator cend()const noexcept{return end();}
    bool empty()const noexcept{return size_==0;}
    size_type size()const noexcept{return size_;}
    size_type max_size()const noexcept{return cx::detail::linked::max_nodes<node>();}
    // A braced key has no deducible type. Bind it to the declared key
    // type while preserving ordinary heterogeneous lookup for typed keys.
    template<class K=Key> iterator find(const K& key){auto s=locate(key);return iterator(s.existing?s.existing:sentinel());}
    template<class K=Key> const_iterator find(const K& key)const{auto s=locate(key);return const_iterator(s.existing?s.existing:sentinel());}
    iterator lower_bound(const Key& key){return iterator(bound(key,false));}
    const_iterator lower_bound(const Key& key)const{return const_iterator(bound(key,false));}
    iterator upper_bound(const Key& key){return iterator(bound(key,true));}
    const_iterator upper_bound(const Key& key)const{return const_iterator(bound(key,true));}
    template<class K> size_type count(const K& key)const{return locate(key).existing?1:0;}
    // Exact Key lookup only, using existing bounded AVL locate. Do
    // not insert, default construct mapped state, or touch a null node.
    // Combined selected runtime supplies the real typed exception.
    T& at(const Key& key) {
        const auto s=locate(key);
        if(!s.existing)throw out_of_range("selected map key not found");
        return element(s.existing).second;
    }
    const T& at(const Key& key)const {
        const auto s=locate(key);
        if(!s.existing)throw out_of_range("selected map key not found");
        return element(s.existing).second;
    }
    template<class K=Key> bool contains(const K& key)const{return locate(key).existing!=nullptr;}
    template<class K,class V> pair<iterator,bool> emplace(K&& key,V&& mapped){
        return emplace_at(nullptr,std::forward<K>(key),std::forward<V>(mapped));
    }
    // Convert the key before lookup. Never forward either operand or
    // allocate a node until an equivalent key has been ruled out.
    template<class... Args> requires (__is_constructible(T,Args&&...))
    pair<iterator,bool> try_emplace(const Key& key,Args&&... args){
        auto s=locate(key);
        if(s.existing)return {iterator(s.existing),false};
        return {iterator(add(s,key,std::forward<Args>(args)...)),true};
    }
    template<class... Args> requires (__is_constructible(T,Args&&...))
    pair<iterator,bool> try_emplace(Key&& key,Args&&... args){
        auto s=locate(key);
        if(s.existing)return {iterator(s.existing),false};
        return {iterator(add(s,std::move(key),std::forward<Args>(args)...)),true};
    }
    // try_emplace leaves both arguments intact on a hit. In that case
    // assign the mapped value without replacing the node or its const key.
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
    template<class K,class V> iterator emplace_hint(const_iterator hint,K&& key,V&& mapped){
        return emplace_at(hint.position_,std::forward<K>(key),std::forward<V>(mapped)).first;
    }
    iterator insert(const_iterator hint,const value_type& v){
        return emplace_hint(hint,v.first,v.second);
    }
    iterator insert(const_iterator hint,value_type&& v){
        return emplace_hint(hint,v.first,std::move(v.second));
    }
    pair<iterator,bool> insert(const value_type& v){return emplace(v.first,v.second);}
    pair<iterator,bool> insert(value_type&& v){return emplace(v.first,std::move(v.second));}
    template<class K=Key> T& operator[](K&& key){
        auto s=locate(key);return element(s.existing?s.existing:add(s,std::forward<K>(key))).second;
    }
    iterator erase(const_iterator where) noexcept {
        link* p=where.position_;
        if(!p||!p->height)__builtin_trap();
        auto* q=p;unsigned steps=0;
        while(q->height){if(++steps>128)__builtin_trap();q=q->parent;}
        if(q!=sentinel())__builtin_trap();
        auto* next=cx::rt::native_map_detail::successor(p);
        cx::rt::native_map_detail::detach(p);--size_;cx::detail::linked::destroy(typed(p));
        return iterator(next);
    }
    iterator erase(iterator where) noexcept{return erase(const_iterator(where));}
    iterator erase(const_iterator first,const_iterator last) noexcept{
        while(first!=last)first=erase(first);return iterator(last.position_);
    }
    template<class K=Key> size_type erase(const K& key){auto s=locate(key);if(!s.existing)return 0;erase(const_iterator(s.existing));return 1;}
    template<class It> void insert(It first,It last){while(first!=last){insert(*first);++first;}}
    void clear()noexcept{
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
};

// Only expose operations whose semantics are shared with the unique-key
// tree. In particular a multi-key copy must reinsert every node and an
// erase by key must remove the entire equivalent range.
template<class Key,class T,class Compare=less<Key>,class Allocator=allocator<pair<const Key,T>>>
class multimap : private map<Key,T,Compare,Allocator> {
    using tree=map<Key,T,Compare,Allocator>;
public:
    using key_type=Key;using mapped_type=T;using value_type=typename tree::value_type;
    using key_compare=Compare;using allocator_type=Allocator;
    using size_type=size_t;using difference_type=ptrdiff_t;
    using iterator=typename tree::iterator;using const_iterator=typename tree::const_iterator;
    using tree::begin;using tree::end;using tree::cbegin;using tree::cend;
    using tree::size;using tree::empty;using tree::clear;using tree::contains;
    using tree::key_comp;using tree::get_allocator;using tree::max_size;
    using tree::lower_bound;using tree::upper_bound;
    multimap()=default;
    explicit multimap(const Compare& compare):tree(compare){}
    multimap(initializer_list<value_type> init,const Compare& compare=Compare()):tree(compare) {
        for(const auto& value:init)insert(value);
    }
    multimap(const multimap& other):tree(other.key_comp()) {
        for(const auto& value:other)insert(value);
    }
    multimap(multimap&&)=default;
    multimap& operator=(multimap&&)=default;
    multimap& operator=(const multimap& other) {
        if(this!=&other)*this=multimap(other);
        return *this;
    }
    template<class V> iterator emplace(const Key& key,V&& value) {
        return this->insert_equivalent(key,std::forward<V>(value));
    }
    template<class V> iterator emplace(Key&& key,V&& value) {
        return this->insert_equivalent(std::move(key),std::forward<V>(value));
    }
    iterator insert(const value_type& value){return emplace(value.first,value.second);}
    iterator insert(value_type&& value){return emplace(value.first,std::move(value.second));}
    iterator find(const Key& key) {
        auto it=lower_bound(key);
        return it!=end()&&!this->compare_(key,it->first)?it:end();
    }
    const_iterator find(const Key& key)const {
        auto it=lower_bound(key);
        return it!=end()&&!this->compare_(key,it->first)?it:end();
    }
    pair<iterator,iterator> equal_range(const Key& key){return {lower_bound(key),upper_bound(key)};}
    pair<const_iterator,const_iterator> equal_range(const Key& key)const{return {lower_bound(key),upper_bound(key)};}
    size_type count(const Key& key)const {
        auto range=equal_range(key);size_type n=0;
        for(auto it=range.first;it!=range.second;++it)++n;
        return n;
    }
    iterator erase(iterator it)noexcept{return tree::erase(it);}
    iterator erase(const_iterator it)noexcept{return tree::erase(it);}
    iterator erase(const_iterator first,const_iterator last)noexcept{return tree::erase(first,last);}
    size_type erase(const Key& key) {
        const auto prior=size();auto range=equal_range(key);
        tree::erase(range.first,range.second);return prior-size();
    }
};

template<class Key, class T, class Compare, class Allocator, class Predicate>
typename map<Key,T,Compare,Allocator>::size_type
erase_if(map<Key,T,Compare,Allocator>& values, Predicate predicate) {
    const auto prior = values.size();
    for (auto it = values.begin(); it != values.end();) {
        if (predicate(*it)) it = values.erase(it);
        else ++it;
    }
    return prior - values.size();
}

// Match the ordered range of actual key/value pairs. Lookup equivalence
// under Compare alone does not establish key equality.
template<class Key, class T, class Compare, class Allocator>
    requires requires(const Key& k, const T& v) { bool(k == k); bool(v == v); }
inline bool operator==(const map<Key,T,Compare,Allocator>& left,
                       const map<Key,T,Compare,Allocator>& right) {
    if (left.size() != right.size()) return false;
    auto other = right.begin();
    for (const auto& item : left) {
        if (!(item.first == other->first) || !(item.second == other->second)) return false;
        ++other;
    }
    return true;
}

// Lexicographic value order uses the key's own relation, independently
// of the comparator used to place nodes in the map.
template<class Key, class T, class Compare, class Allocator>
    requires requires(const Key& k, const T& v) { bool(k < k); bool(v < v); }
inline bool operator<(const map<Key,T,Compare,Allocator>& left,
                      const map<Key,T,Compare,Allocator>& right) {
    auto a = left.begin();
    auto b = right.begin();
    while (a != left.end() && b != right.end()) {
        if (a->first < b->first) return true;
        if (b->first < a->first) return false;
        if (a->second < b->second) return true;
        if (b->second < a->second) return false;
        ++a;
        ++b;
    }
    return a == left.end() && b != right.end();
}
} // namespace std
