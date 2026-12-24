// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/mdspan_subview.hpp requires the freestanding SDK; use <mdspan> when hosted"
#endif
#include "mdspan.hpp"

namespace std {
struct full_extent_t { explicit constexpr full_extent_t() = default; };
inline constexpr full_extent_t full_extent{};

template<class OffsetType, class ExtentType, class StrideType>
struct strided_slice {
    OffsetType offset;
    ExtentType extent;
    StrideType stride;
};
template<class OffsetType, class ExtentType, class StrideType>
strided_slice(OffsetType, ExtentType, StrideType) -> strided_slice<OffsetType, ExtentType, StrideType>;
}

namespace cx {
// Select the half-open interval [first, last) from one mdspan dimension.
template<class I>
struct mdspan_range {
    I first;
    I last;
};
template<class I, class J>
    requires (detail::md::index_argument<I> && detail::md::index_argument<J>)
constexpr auto range(I first, J last) noexcept {
    using index_type = std::common_type_t<std::remove_cvref_t<I>, std::remove_cvref_t<J>>;
    return mdspan_range<index_type>{static_cast<index_type>(first), static_cast<index_type>(last)};
}
}

namespace cx::detail::md::subview {
template<class T> inline constexpr bool is_range = false;
template<class I> inline constexpr bool is_range<cx::mdspan_range<I>> = true;
template<class T> inline constexpr bool is_strided_slice = false;
template<class O, class E, class S>
inline constexpr bool is_strided_slice<std::strided_slice<O, E, S>> = true;
template<class T> inline constexpr bool is_full = is_same_v<remove_cvref_t<T>, std::full_extent_t>;
template<class T> inline constexpr bool is_index = index_argument<T>;
template<class T> inline constexpr bool is_selection = is_full<T> || is_range<remove_cvref_t<T>> || is_strided_slice<remove_cvref_t<T>> || is_index<T>;

template<class... S>
constexpr size_t output_rank = (size_t(0) + ... + (is_index<S> ? size_t(0) : size_t(1)));

template<class Source, class... S, size_t... N>
constexpr auto make_subview(const Source& source, index_sequence<N...>, const S&... selections) {
    using index_type = typename Source::index_type;
    constexpr size_t R = output_rank<S...>;
    using extents_type = dextents<index_type, R>;
    using mapping_type = layout_stride::mapping<extents_type>;
    array<index_type, R> shape_values{};
    array<index_type, R> strides{};
    array<index_type, Source::rank()> starts{};
    size_t out = 0;
    size_t dim = 0;
    auto collect = [&](const auto& selection) constexpr {
        using Selection = remove_cvref_t<decltype(selection)>;
        const index_type source_extent = source.extent(dim);
        if constexpr (is_full<Selection>) {
            starts[dim] = 0;
            shape_values[out] = source_extent;
            strides[out++] = source.stride(dim);
        } else if constexpr (is_range<Selection>) {
            const index_type first = cast<index_type>(selection.first);
            const index_type last = cast<index_type>(selection.last);
            if (first > last || last > source_extent) failure();
            starts[dim] = first;
            shape_values[out] = last - first;
            strides[out++] = source.stride(dim);
        } else if constexpr (is_strided_slice<Selection>) {
            const index_type first = cast<index_type>(selection.offset);
            const index_type count = cast<index_type>(selection.extent);
            const index_type step = cast<index_type>(selection.stride);
            if (step == 0 || first > source_extent || count > source_extent - first) failure();
            starts[dim] = first;
            // Division and remainder avoid overflowing count + step - 1.
            shape_values[out] = count / step + static_cast<index_type>(count % step != 0);
            strides[out] = multiply(cast<index_type>(source.stride(dim)), step);
            ++out;
        } else {
            starts[dim] = cast<index_type>(selection);
            if (starts[dim] >= source_extent) failure();
        }
        ++dim;
    };
    (collect(selections), ...);
    index_type offset = 0;
    for (size_t d = 0; d < Source::rank(); ++d)
        offset = add(offset, multiply(starts[d], cast<index_type>(source.stride(d))));
    const extents_type shape(shape_values);
    const mapping_type mapping(shape, strides);
    using accessor_type = typename Source::accessor_type;
    using result_type = mdspan<typename Source::element_type, extents_type, layout_stride, accessor_type>;
    auto handle = source.accessor().offset(source.data_handle(), cast<size_t>(offset));
    return result_type(handle, mapping, source.accessor());
}
}

namespace std {
template<class Element, class Extents, class Layout, class Accessor, class... S>
    requires (sizeof...(S) == Extents::rank() && (cx::detail::md::subview::is_selection<S> && ...))
constexpr auto submdspan(const mdspan<Element, Extents, Layout, Accessor>& source, S... selections) {
    return cx::detail::md::subview::make_subview(source, make_index_sequence<Extents::rank()>{}, selections...);
}
template<class Element, class Extents, class Layout, class Accessor, class... S>
    requires (sizeof...(S) == Extents::rank() && (cx::detail::md::subview::is_selection<S> && ...))
constexpr auto subview(const mdspan<Element, Extents, Layout, Accessor>& source, S... selections) {
    return submdspan(source, selections...);
}
}
