// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/utility_core.hpp>
#include <cx/iterator_core.hpp>

// Owning SDK's independent iterator primitives. These require only a valid
// input range [first,last) and, where used, a readable equality/predicate.
// Output operations require a valid writable destination of sufficient extent.
// No allocation, host standard header, hosted fallback, or iterator-category
// machinery is needed. This is not a complete <algorithm> implementation.
namespace cx::rt::algorithm {

// Two same-type objects, exactly one less-than comparison, first on
// equivalence. The returned reference borrows the chosen argument;
// temporaries must be consumed within their full-expression.
template<class T>
constexpr const T& min(const T& a,const T& b) {
    return b < a ? b : a;
}

template<class Input, class Value>
constexpr Input find(Input first, Input last, const Value& value) {
    for (; first != last; ++first)
        if (*first == value) return first;
    return last;
}

// Count the readable matching elements of a valid reachable range with
// representable distance, exactly one equality query per element. Use the
// actual iterator difference type, no pointer subtraction or allocation.
template<class Input, class Value>
constexpr typename cx::rt::iterator_traits<Input>::difference_type count(
    Input first, Input last, const Value& value) {
    typename cx::rt::iterator_traits<Input>::difference_type n = 0;
    for (; first != last; ++first)
        if (*first == value) ++n;
    return n;
}

template<class Input, class Predicate>
constexpr Input find_if(Input first, Input last, Predicate pred) {
    for (; first != last; ++first)
        if (pred(*first)) return first;
    return last;
}

template<class Input, class Predicate>
constexpr bool any_of(Input first, Input last, Predicate pred) {
    for (; first != last; ++first)
        if (pred(*first)) return true;
    return false;
}

template<class Input, class Predicate>
constexpr bool all_of(Input first, Input last, Predicate pred) {
    for (; first != last; ++first)
        if (!pred(*first)) return false;
    return true;
}

template<class Input, class Predicate>
constexpr bool none_of(Input first, Input last, Predicate pred) {
    for (; first != last; ++first)
        if (pred(*first)) return false;
    return true;
}

// First-range equality; the caller supplies an accessible second range
// of at least the first range's length. Empty returns true without
// acquiring either value. Stop at the first false comparison, without
// advancing either cursor past that mismatch. No allocation/category
// requirements, second-range length discovery, or parallel overload.
template<class Input1, class Input2>
constexpr bool equal(Input1 first, Input1 last, Input2 second) {
    for (; first != last; ++first) {
        if (!(*first == *second)) return false;
        ++second;
    }
    return true;
}

template<class Input1, class Input2, class Predicate>
constexpr bool equal(Input1 first, Input1 last, Input2 second, Predicate pred) {
    for (; first != last; ++first) {
        if (!pred(*first, *second)) return false;
        ++second;
    }
    return true;
}

// As for the ordinary copy algorithm, the destination must not begin
// within the source range. The result is the end of the written output.
template<class Input, class Output>
constexpr Output copy(Input first, Input last, Output out) {
    for (; first != last; ++first) {
        *out = *first;
        ++out;
    }
    return out;
}

// Valid reachable source range and writable destination with enough
// extent (or a distinct live append owner). The output must not begin
// within the source or invalidate it. One genuine move-assignment per
// element in order; throwing operations preserve only completed prefix.
// No allocation by the algorithm, raw bytes or source erase/clear.
template<class Input, class Output>
constexpr Output move(Input first, Input last, Output out) {
    for (; first != last; ++first) {
        *out = cx::rt::move(*first);
        ++out;
    }
    return out;
}

template<class Forward, class Value>
constexpr void fill(Forward first, Forward last, const Value& value) {
    for (; first != last; ++first)
        *first = value;
}

// A caller may use the same range as input and output. The operation must
// not invalidate the ranges or modify elements of the participating ranges.
template<class Input, class Output, class UnaryOperation>
constexpr Output transform(Input first, Input last, Output out, UnaryOperation op) {
    for (; first != last; ++first) {
        *out = op(*first);
        ++out;
    }
    return out;
}

// An extent is nonnegative and representable for a valid forward range.
// Unlike full std::distance, this primitive does not accept negative
// displacement, and makes no promises about arbitrary iterator categories.
using extent_type = decltype(sizeof(0));

template<class Forward>
constexpr extent_type forward_distance(Forward first, Forward last) {
    extent_type count = 0;
    for (; first != last; ++first) ++count;
    return count;
}

template<class T>
constexpr extent_type forward_distance(T* first, T* last) {
    // Both pointers designate the same array (or one past it) with
    // representable difference and last reachable forward from first.
    return first == last ? 0 : static_cast<extent_type>(last - first);
}

template<class Forward>
constexpr void advance_forward(Forward& first, extent_type count) {
    // The caller owns a valid reachable range containing count steps.
    for (; count != 0; --count) ++first;
}

template<class T>
constexpr void advance_forward(T*& first, extent_type count) {
    if (count != 0) first += count;
}

// The ordinary kernel supports actual writable lvalue elements with
// move construction and move assignment. Proxy/ADL-specific swap
// customization is not provided by this internal primitive.
template<class T>
constexpr void swap_elements(T& a, T& b) {
    T temporary(static_cast<T&&>(a));
    a = static_cast<T&&>(b);
    b = static_cast<T&&>(temporary);
}

template<class Bidirectional>
constexpr void reverse(Bidirectional first, Bidirectional last) {
    while (first != last) {
        --last;
        if (!(first != last)) break;
        cx::rt::algorithm::swap_elements(*first, *last);
        ++first;
    }
}

// Precondition: a reachable range partitioned by comp(element,value),
// with extent representable in extent_type. No default comparator or
// iterator taxonomy is invented; the current actual vendor call has
// an explicit heterogeneous comparator. The result is the first false.
template<class Forward, class Value, class Compare>
constexpr Forward lower_bound(Forward first, Forward last, const Value& value, Compare comp) {
    extent_type count = cx::rt::algorithm::forward_distance(first, last);
    while (count != 0) {
        const extent_type step = count / 2;
        Forward middle = first;
        cx::rt::algorithm::advance_forward(middle, step);
        if (comp(*middle, value)) {
            ++middle;
            first = middle;
            count -= step + 1;
        } else {
            count = step;
        }
    }
    return first;
}

struct less_values {
    template<class Left, class Right>
    constexpr bool operator()(const Left& left, const Right& right) const {
        return left < right;
    }
};

// Valid reachable range partitioned by !comp(value,element), with
// representable extent. First element strictly beyond the value in that
// ordering; equivalent elements remain in the preceding partition.
// Contiguous pointers use constant-time distance/advance, while a genuine
// forward cursor only promises logarithmic comparisons and linear steps.
template<class Forward, class Value, class Compare>
constexpr Forward upper_bound(Forward first, Forward last, const Value& value, Compare comp) {
    extent_type count = cx::rt::algorithm::forward_distance(first, last);
    while (count != 0) {
        const extent_type step = count / 2;
        Forward middle = first;
        cx::rt::algorithm::advance_forward(middle, step);
        if (comp(value, *middle)) {
            count = step;
        } else {
            ++middle;
            first = middle;
            count -= step + 1;
        }
    }
    return first;
}

template<class Forward, class Value>
constexpr Forward upper_bound(Forward first, Forward last, const Value& value) {
    return cx::rt::algorithm::upper_bound(first, last, value, less_values{});
}

// Comparator must establish the actual sorted/partitioned ordering in
// both element/value directions. Once lower_bound is found, only one
// reverse-direction comparison (unless at end) is necessary.
template<class Forward, class Value, class Compare>
constexpr bool binary_search(Forward first, Forward last, const Value& value, Compare comp) {
    const Forward candidate = cx::rt::algorithm::lower_bound(first, last, value, comp);
    return candidate != last && !comp(value, *candidate);
}

template<class Forward, class Value>
constexpr bool binary_search(Forward first, Forward last, const Value& value) {
    return cx::rt::algorithm::binary_search(first, last, value, less_values{});
}

// Stable retained prefix, returns its new end; does not destroy elements
// or publish a container size. The tail remains valid, unspecified state.
// The caller must keep the compared value stable during compaction.
template<class Forward, class Value>
constexpr Forward remove(Forward first, Forward last, const Value& value) {
    first = cx::rt::algorithm::find(first, last, value);
    if (first == last) return first;
    Forward candidate = first;
    ++candidate;
    for (; candidate != last; ++candidate) {
        if (!(*candidate == value)) {
            *first = cx::rt::move(*candidate);
            ++first;
        }
    }
    return first;
}

} // namespace cx::rt::algorithm
