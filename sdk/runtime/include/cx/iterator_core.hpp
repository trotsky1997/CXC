// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/type_traits_core.hpp>

namespace cx::rt {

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

} // namespace cx::rt
