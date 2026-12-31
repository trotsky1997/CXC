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

template<class T>
constexpr const T& max(const T& a,const T& b) {
    return a < b ? b : a;
}

template<class Input, class Value>
constexpr Input find(Input first, Input last, const Value& value) {
    for (; first != last; ++first)
        if (*first == value) return first;
    return last;
}

template<class Forward, class Value>
constexpr void replace(Forward first, Forward last, const Value& old_value, const Value& new_value) {
    for (; first != last; ++first)
        if (*first == old_value) *first = new_value;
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
constexpr Input find_if_not(Input first, Input last, Predicate pred) {
    for (; first != last; ++first)
        if (!pred(*first)) return first;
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

template<class Input1, class Input2>
constexpr bool equal(Input1 first, Input1 last, Input2 second, Input2 end) {
    for (; first != last && second != end; ++first, ++second)
        if (!(*first == *second)) return false;
    return first == last && second == end;
}

template<class Input1, class Input2, class Predicate>
constexpr bool equal(Input1 first, Input1 last, Input2 second, Input2 end, Predicate pred) {
    for (; first != last && second != end; ++first, ++second)
        if (!pred(*first, *second)) return false;
    return first == last && second == end;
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

template<class Input, class Size, class Output>
constexpr Output copy_n(Input first, Size count, Output out) {
    if (count > 0) {
        *out = *first;
        ++out;
        while (--count > 0) {
            ++first;
            *out = *first;
            ++out;
        }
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

template<class Output,class Count,class Value> requires (__is_integral(Count))
constexpr Output fill_n(Output first,Count count,const Value& value) {
    while (count>0) {
        *first=value;
        ++first;
        --count;
    }
    return first;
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
// with extent representable in extent_type. The result is the first
// false. Only the element-to-value comparison direction is required.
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

// The caller supplies ordered bounds and retains the referents. Keep the
// original argument when it compares equivalent to either boundary.
template<class T,class Compare>
constexpr const T& clamp(const T& value,const T& lo,const T& hi,Compare less) {
    return less(value,lo) ? lo : less(hi,value) ? hi : value;
}

template<class T>
constexpr const T& clamp(const T& value,const T& lo,const T& hi) {
    return cx::rt::algorithm::clamp(value,lo,hi,less_values{});
}

template<class Forward, class Value>
constexpr Forward lower_bound(Forward first, Forward last, const Value& value) {
    return cx::rt::algorithm::lower_bound(first, last, value, less_values{});
}

// The left range wins ties. Neither input overlaps the output and both
// are sorted in the same order. No indexed or backward access is needed.
template<class Input1, class Input2, class Output, class Compare>
constexpr Output merge(Input1 first, Input1 last, Input2 next, Input2 end, Output out, Compare comp) {
    while (first != last && next != end) {
        if (comp(*next, *first)) {
            *out = *next;
            ++next;
        } else {
            *out = *first;
            ++first;
        }
        ++out;
    }
    while (first != last) { *out = *first; ++out; ++first; }
    while (next != end) { *out = *next; ++out; ++next; }
    return out;
}

template<class Input1, class Input2, class Output>
constexpr Output merge(Input1 first, Input1 last, Input2 next, Input2 end, Output out) {
    return cx::rt::algorithm::merge(first, last, next, end, out, less_values{});
}

// Exchange the common prefix of adjacent runs, then work on the strictly
// shorter unresolved suffix. No subtraction on unrelated iterators.
template<class Forward>
constexpr Forward rotate(Forward first, Forward middle, Forward last) {
    if (first == middle) return last;
    if (middle == last) return first;
    Forward result = first;
    cx::rt::algorithm::advance_forward(result, cx::rt::algorithm::forward_distance(middle, last));
    while (middle != last) {
        Forward next = middle;
        while (first != middle && next != last) {
            cx::rt::algorithm::swap_elements(*first, *next);
            ++first;
            ++next;
        }
        if (first == middle) middle = next;
    }
    return result;
}

// Each half ends with its rejected subsequence. Rotate the left rejections
// past the right matches, preserving the relative order of both groups.
template<class Bidirectional, class Predicate>
constexpr Bidirectional partition_runs(Bidirectional first, extent_type size, Predicate& pred) {
    if (size < 2) {
        if (size && pred(*first)) ++first;
        return first;
    }
    const extent_type left = size / 2;
    Bidirectional middle = first;
    cx::rt::algorithm::advance_forward(middle, left);
    Bidirectional a = cx::rt::algorithm::partition_runs(first, left, pred);
    Bidirectional b = cx::rt::algorithm::partition_runs(middle, size - left, pred);
    return cx::rt::algorithm::rotate(a, middle, b);
}

template<class Bidirectional, class Predicate>
constexpr Bidirectional stable_partition(Bidirectional first, Bidirectional last, Predicate pred) {
    return cx::rt::algorithm::partition_runs(first, cx::rt::algorithm::forward_distance(first, last), pred);
}

// Random-access ranges with live, movable lvalues and a strict weak order.
// A child exists only in the first half, so doubling the parent and
// adding one cannot wrap. The heap is stored entirely in the input.
template<class Random, class Compare>
constexpr void sift_down(Random first, extent_type root, extent_type count, Compare& comp) {
    while (root < count / 2) {
        extent_type child = root * 2 + 1;
        if (child + 1 < count && comp(first[child], first[child + 1])) ++child;
        if (!comp(first[root], first[child])) break;
        cx::rt::algorithm::swap_elements(first[root], first[child]);
        root = child;
    }
}

template<class Random, class Compare>
constexpr void push_heap(Random first, Random last, Compare comp) {
    if (first == last) return;
    extent_type child = static_cast<extent_type>(last - first) - 1;
    while (child != 0) {
        const extent_type parent = (child - 1) / 2;
        if (!comp(first[parent], first[child])) break;
        cx::rt::algorithm::swap_elements(first[parent], first[child]);
        child = parent;
    }
}

template<class Random>
constexpr void push_heap(Random first, Random last) {
    cx::rt::algorithm::push_heap(first, last, less_values{});
}

template<class Random, class Compare>
constexpr void pop_heap(Random first, Random last, Compare comp) {
    if (first == last) return;
    const extent_type tail = static_cast<extent_type>(last - first) - 1;
    if (!tail) return;
    cx::rt::algorithm::swap_elements(first[0], first[tail]);
    cx::rt::algorithm::sift_down(first, 0, tail, comp);
}

template<class Random>
constexpr void pop_heap(Random first, Random last) {
    cx::rt::algorithm::pop_heap(first, last, less_values{});
}

// Every internal node is sifted once, with both subtrees already heaps.
template<class Random, class Compare>
constexpr void build_heap(Random first, extent_type count, Compare& comp) {
    for (extent_type parent = count / 2; parent != 0; --parent)
        cx::rt::algorithm::sift_down(first, parent - 1, count, comp);
}

template<class Random, class Compare>
constexpr void make_heap(Random first, Random last, Compare comp) {
    if (first != last)
        cx::rt::algorithm::build_heap(first, static_cast<extent_type>(last - first), comp);
}

template<class Random>
constexpr void make_heap(Random first, Random last) {
    cx::rt::algorithm::make_heap(first, last, less_values{});
}

// Bottom-up heap construction and extraction give O(n log n) worst-case
// comparisons without recursion or auxiliary element storage.
template<class Random, class Compare>
constexpr void sort(Random first, Random last, Compare comp) {
    if (first == last) return;
    extent_type count = static_cast<extent_type>(last - first);
    cx::rt::algorithm::build_heap(first, count, comp);
    while (count > 1) {
        --count;
        cx::rt::algorithm::swap_elements(first[0], first[count]);
        cx::rt::algorithm::sift_down(first, 0, count, comp);
    }
}

template<class Random>
constexpr void sort(Random first, Random last) {
    cx::rt::algorithm::sort(first, last, less_values{});
}

// Only adjacent equivalent elements are removed. Never self-move the
// original prefix. The caller owns and destroys the remaining tail.
template<class Forward, class Equal>
constexpr Forward unique(Forward first, Forward last, Equal equal) {
    if (first == last) return first;
    Forward next = first;
    while (++next != last) {
        if (!equal(*first, *next)) {
            ++first;
            if (first != next) *first = cx::rt::move(*next);
        }
    }
    return ++first;
}

struct equal_values {
    template<class Left, class Right>
    constexpr bool operator()(const Left& left, const Right& right) const {
        return left == right;
    }
};

template<class Forward>
constexpr Forward unique(Forward first, Forward last) {
    return cx::rt::algorithm::unique(first, last, equal_values{});
}

// The first element of the first matching pair. Never acquire a
// successor at end, including the empty null range.
template<class Forward, class Equal>
constexpr Forward adjacent_find(Forward first, Forward last, Equal equal) {
    if (first == last) return last;
    Forward next = first;
    while (++next != last) {
        if (equal(*first, *next)) return first;
        first = next;
    }
    return last;
}

template<class Forward>
constexpr Forward adjacent_find(Forward first, Forward last) {
    return cx::rt::algorithm::adjacent_find(first, last, equal_values{});
}

template<class Forward, class Compare>
constexpr bool is_sorted(Forward first, Forward last, Compare comp) {
    if (first == last) return true;
    Forward next = first;
    while (++next != last) {
        if (comp(*next, *first)) return false;
        first = next;
    }
    return true;
}

template<class Forward>
constexpr bool is_sorted(Forward first, Forward last) {
    return cx::rt::algorithm::is_sorted(first, last, less_values{});
}

template<class Forward, class Compare>
constexpr Forward max_element(Forward first, Forward last, Compare comp) {
    if (first == last) return last;
    Forward best = first;
    while (++first != last)
        if (comp(*best, *first)) best = first;
    return best;
}

template<class Forward>
constexpr Forward max_element(Forward first, Forward last) {
    return cx::rt::algorithm::max_element(first, last, less_values{});
}

template<class Forward, class Compare>
constexpr Forward min_element(Forward first, Forward last, Compare comp) {
    auto reverse = [&](const auto& a,const auto& b) { return comp(b,a); };
    return cx::rt::algorithm::max_element(first, last, reverse);
}

template<class Forward>
constexpr Forward min_element(Forward first, Forward last) {
    return cx::rt::algorithm::min_element(first, last, less_values{});
}

// Compare each pair once, then its smaller and larger members against
// the extrema. Keep the first minimum and the last equivalent maximum.
template<class Forward, class Compare>
constexpr cx::rt::pair<Forward,Forward> minmax_element(Forward first, Forward last, Compare comp) {
    Forward low = first;
    Forward high = first;
    if (first == last || ++first == last) return {low,high};
    if (comp(*first, *low)) low = first;
    else high = first;
    while (++first != last) {
        Forward a = first;
        ++first;
        if (first == last) {
            if (comp(*a, *low)) low = a;
            else if (!comp(*a, *high)) high = a;
            break;
        }
        Forward b = first;
        if (comp(*b, *a)) { b = a; a = first; }
        if (comp(*a, *low)) low = a;
        if (!comp(*b, *high)) high = b;
    }
    return {low,high};
}

template<class Forward>
constexpr cx::rt::pair<Forward,Forward> minmax_element(Forward first, Forward last) {
    return cx::rt::algorithm::minmax_element(first, last, less_values{});
}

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

template<class Forward, class Value, class Compare>
constexpr cx::rt::pair<Forward,Forward> equal_range(Forward first, Forward last, const Value& value, Compare comp) {
    Forward low = cx::rt::algorithm::lower_bound(first, last, value, comp);
    Forward high = cx::rt::algorithm::upper_bound(low, last, value, comp);
    return {low,high};
}

template<class Forward, class Value>
constexpr cx::rt::pair<Forward,Forward> equal_range(Forward first, Forward last, const Value& value) {
    return cx::rt::algorithm::equal_range(first, last, value, less_values{});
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

// Compact into the first hole. Inspect each element once, preserving
// order and avoiding self-move even for move-only elements.
template<class Forward, class Predicate>
constexpr Forward remove_if(Forward first, Forward last, Predicate pred) {
    for (; first != last; ++first)
        if (pred(*first)) break;
    if (first == last) return first;
    Forward candidate = first;
    while (++candidate != last) {
        if (!pred(*candidate)) {
            *first = cx::rt::move(*candidate);
            ++first;
        }
    }
    return first;
}

// Merge adjacent sorted runs without scratch allocation. Split the longer
// run, then rotate the middle blocks while keeping each block in order.
// A left pivot precedes equal right elements (lower_bound); a right pivot
// follows equal left elements (upper_bound). This preserves stable order.
template<class Bidirectional, class Compare>
constexpr void inplace_merge(Bidirectional first, Bidirectional middle, Bidirectional last, Compare comp) {
    if (first == middle || middle == last) return;
    Bidirectional before = middle;
    --before;
    if (!comp(*middle, *before)) return;

    const extent_type left = cx::rt::algorithm::forward_distance(first, middle);
    const extent_type right = cx::rt::algorithm::forward_distance(middle, last);
    if (left == 1 && right == 1) {
        cx::rt::algorithm::swap_elements(*first, *middle);
        return;
    }
    Bidirectional a = first;
    Bidirectional b = middle;
    if (left > right) {
        cx::rt::algorithm::advance_forward(a, left / 2);
        b = cx::rt::algorithm::lower_bound(middle, last, *a, comp);
    } else {
        cx::rt::algorithm::advance_forward(b, right / 2);
        a = cx::rt::algorithm::upper_bound(first, middle, *b, comp);
    }
    Bidirectional split = a;
    cx::rt::algorithm::advance_forward(split, cx::rt::algorithm::forward_distance(middle, b));
    if (a != middle && middle != b) {
        cx::rt::algorithm::reverse(a, middle);
        cx::rt::algorithm::reverse(middle, b);
        cx::rt::algorithm::reverse(a, b);
    }
    cx::rt::algorithm::inplace_merge(first, a, split, comp);
    cx::rt::algorithm::inplace_merge(split, b, last, comp);
}

template<class Bidirectional>
constexpr void inplace_merge(Bidirectional first, Bidirectional middle, Bidirectional last) {
    cx::rt::algorithm::inplace_merge(first, middle, last, less_values{});
}

// Merge adjacent runs of increasing width. Bound both the trailing run
// and width growth by the remaining live extent. No scratch allocation.
template<class Random, class Compare>
constexpr void stable_sort(Random first, Random last, Compare comp) {
    if (first == last) return;
    const extent_type size = static_cast<extent_type>(last - first);
    for (extent_type width = 1; width < size; width += width) {
        extent_type offset = 0;
        while (size - offset > width) {
            const extent_type middle = offset + width;
            const extent_type end = size - middle < width ? size : middle + width;
            cx::rt::algorithm::inplace_merge(first + offset, first + middle, first + end, comp);
            offset = end;
        }
        if (width > size / 2) break;
    }
}

template<class Random>
constexpr void stable_sort(Random first, Random last) {
    cx::rt::algorithm::stable_sort(first, last, less_values{});
}

// Both input ranges use the same ordering. Each equal occurrence in the
// second range consumes a separate occurrence in the first.
template<class Input1, class Input2, class Compare>
constexpr bool includes(Input1 first, Input1 last, Input2 next, Input2 end, Compare comp) {
    for (; next != end; ++first) {
        if (first == last || comp(*next, *first)) return false;
        if (!comp(*first, *next)) ++next;
    }
    return true;
}

template<class Input1, class Input2>
constexpr bool includes(Input1 first, Input1 last, Input2 next, Input2 end) {
    return cx::rt::algorithm::includes(first, last, next, end, less_values{});
}

// Only the first range supplies output elements. Each match consumes one
// occurrence on each side, preserving the first range's order within ties.
template<class Input1, class Input2, class Output, class Compare = less_values>
constexpr Output set_intersection(Input1 first, Input1 last, Input2 next, Input2 end,
                                  Output out, Compare comp = {}) {
    while (first != last && next != end) {
        if (comp(*first, *next)) ++first;
        else if (comp(*next, *first)) ++next;
        else {
            *out = *first;
            ++out;
            ++first;
            ++next;
        }
    }
    return out;
}

template<class Input1, class Input2, class Output, class Compare = less_values>
constexpr Output set_difference(Input1 first, Input1 last, Input2 next, Input2 end,
                                Output out, Compare comp = {}) {
    while (first != last) {
        if (next == end || comp(*first, *next)) {
            *out = *first;
            ++out;
            ++first;
        } else if (comp(*next, *first)) ++next;
        else {
            ++first;
            ++next;
        }
    }
    return out;
}

} // namespace cx::rt::algorithm

namespace cx::rt::algorithm {
template<class Input,class Predicate>
constexpr typename cx::rt::iterator_traits<Input>::difference_type
count_if(Input first,Input last,Predicate predicate) {
    typename cx::rt::iterator_traits<Input>::difference_type count=0;
    for(;first!=last;++first)if(predicate(*first))++count;
    return count;
}
}
