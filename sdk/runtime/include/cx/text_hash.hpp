// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <bits/functional_hash.h>
#include <bits/char_traits.h>
#include <cstddef>
#include <type_traits>
namespace std{
template<class>class allocator;
template<class C,class Traits,class Allocator>class basic_string;
template<class C,class Traits>class basic_string_view;
}
namespace cx::detail::text_key{
template<class C>constexpr std::size_t value(const C* text,std::size_t count)noexcept{
    std::size_t result=0;
    for(std::size_t i=0;i<count;++i)result=result*131+static_cast<std::make_unsigned_t<C>>(text[i]);
    return result;
}
}
namespace std{
template<class C>struct hash<basic_string_view<C,char_traits<C>>>{
    size_t operator()(basic_string_view<C,char_traits<C>> text)const noexcept{
        return cx::detail::text_key::value(text.data(),text.size());
    }
};
template<class C>struct hash<basic_string<C,char_traits<C>,allocator<C>>>{
    size_t operator()(const basic_string<C,char_traits<C>,allocator<C>>& text)const noexcept{
        return cx::detail::text_key::value(text.data(),text.size());
    }
};
}
