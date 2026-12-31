// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/type_traits_core.hpp>

namespace cx::rt {

struct output_iterator_tag {};
struct input_iterator_tag {};
struct forward_iterator_tag : input_iterator_tag {};
struct bidirectional_iterator_tag : forward_iterator_tag {};
struct random_access_iterator_tag : bidirectional_iterator_tag {};

// Explicit nested declarations only, or actual object pointers. This is
// deliberately not inference for incomplete/proxy/output iterators. The
// tags do not establish range safety or validate an iterator's operations.
template<class Iterator> struct iterator_traits {
    using difference_type = typename Iterator::difference_type;
    using value_type = typename Iterator::value_type;
    using pointer = typename Iterator::pointer;
    using reference = typename Iterator::reference;
    using iterator_category = typename Iterator::iterator_category;
};

template<class T> struct iterator_traits<T*> {
    using difference_type = decltype(static_cast<const char*>(nullptr)
                                    - static_cast<const char*>(nullptr));
    using value_type = remove_cv_t<T>;
    using pointer = T*;
    using reference = T&;
    using iterator_category = random_access_iterator_tag;
};


// Finite selected advance: the actual SDK categories are canonical and
// all admitted iterators use the Linux x64 signed pointer difference.
// Live owner/range/reachability remain caller preconditions; the
// category and distance checks do not prove arbitrary iterator safety.
template<class Iterator, class Distance>
constexpr void advance(Iterator& position, Distance displacement) {
    using Traits = iterator_traits<Iterator>;
    using Difference = typename Traits::difference_type;
    using Category = typename Traits::iterator_category;
    using PointerDifference = decltype(static_cast<const char*>(nullptr)
                                     - static_cast<const char*>(nullptr));
    static_assert(is_same<Difference, PointerDifference>::value,
                  "selected advance requires the native signed pointer difference");
    static_assert(is_same<Distance,int>::value ||
                  is_same<Distance,PointerDifference>::value,
                  "selected advance requires a signed int or pointer difference");
    static_assert(is_same<Category,input_iterator_tag>::value ||
                  is_same<Category,forward_iterator_tag>::value ||
                  is_same<Category,bidirectional_iterator_tag>::value ||
                  is_same<Category,random_access_iterator_tag>::value,
                  "selected advance requires a supported iterator category");
    // Both admitted source types convert exactly to PointerDifference.
    Difference n = static_cast<Difference>(displacement);
    if (n == 0) return; // no operation, including a null pointer at zero
    if constexpr (is_same<Category,random_access_iterator_tag>::value) {
        position += n;
    } else if constexpr (is_same<Category,bidirectional_iterator_tag>::value) {
        // Never negate n: even the signed minimum has no overflow here.
        while (n > 0) { ++position; --n; }
        while (n < 0) { --position; ++n; }
    } else {
        // The standard requires nonnegative displacement for these
        // categories. Deterministic native contract failure before any
        // iterator operation, not a silently successful no-op.
        if (n < 0) __builtin_trap();
        while (n > 0) { ++position; --n; }
    }
}


// Return the displaced iterator value using the already selected
// signed/category-aware advance. The caller supplies a live reachable
// range and a representable difference; copying an input iterator
// does not establish independent single-pass traversal or lifetime.
template<class Iterator>
constexpr Iterator next(Iterator position,
                        typename iterator_traits<Iterator>::difference_type count=1) {
    cx::rt::advance(position,count);
    return position;
}


// Genuine inverse movement on a copied iterator. Do not form -count:
// the signed minimum is not representable when negated. The underlying
// owner/range must remain live and the requested movement reachable.
template<class Iterator>
constexpr Iterator prev(Iterator position,
                        typename iterator_traits<Iterator>::difference_type count=1) {
    using Traits=iterator_traits<Iterator>;
    using Difference=typename Traits::difference_type;
    using Category=typename Traits::iterator_category;
    using PointerDifference=typename iterator_traits<char*>::difference_type;
    static_assert(is_same<Difference,PointerDifference>::value,
                  "selected prev requires native signed pointer difference");
    static_assert(is_same<Category,bidirectional_iterator_tag>::value ||
                  is_same<Category,random_access_iterator_tag>::value,
                  "selected prev requires bidirectional or random access");
    if(count==0)return position;
    if constexpr(is_same<Category,random_access_iterator_tag>::value) {
        position-=count;
    } else if constexpr(is_same<Category,bidirectional_iterator_tag>::value) {
        while(count>0){--position;--count;}
        while(count<0){++position;++count;}
    }
    return position;
}


// Signed selected distance. Non-random iterators must have a live
// forward-reachable end; random endpoints must share a valid range
// with representable difference. No reverse guess or lifetime proof.
template<class Iterator>
constexpr typename iterator_traits<Iterator>::difference_type
distance(Iterator first,Iterator last) {
    using Traits=iterator_traits<Iterator>;
    using Difference=typename Traits::difference_type;
    using Category=typename Traits::iterator_category;
    using PointerDifference=typename iterator_traits<char*>::difference_type;
    static_assert(is_same<Difference,PointerDifference>::value,
                  "selected distance requires native signed pointer difference");
    static_assert(is_same<Category,input_iterator_tag>::value ||
                  is_same<Category,forward_iterator_tag>::value ||
                  is_same<Category,bidirectional_iterator_tag>::value ||
                  is_same<Category,random_access_iterator_tag>::value,
                  "selected distance requires a supported iterator category");
    if constexpr(is_same<Category,random_access_iterator_tag>::value) {
        if(first==last)return 0; // includes two null pointer endpoints
        return last-first;
    } else {
        Difference count=0;
        while(first!=last) {
            if(count==static_cast<Difference>(__PTRDIFF_MAX__))__builtin_trap();
            ++first;++count;
        }
        return count;
    }
}

} // namespace cx::rt
