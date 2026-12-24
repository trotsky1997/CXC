// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "istream.hpp"
#include <string_view>

namespace cx::detail::streams {
template<class C> struct quoted_output {
    const C* data;
    std::size_t size;
    C delimiter, escape;
    bool valid = true;
};
template<class C,class Traits,class Alloc> struct quoted_string {
    std::basic_string<C,Traits,Alloc>* value;
    C delimiter, escape;
};

template<class C,class Traits>
std::basic_ostream<C,Traits>& insert_quoted(std::basic_ostream<C,Traits>& stream,
                                           quoted_output<C> value) {
    if(!stream.good())return stream.__formatted(nullptr,0);
    if(!value.valid){stream.width(0);stream.setstate(std::ios_base::badbit);return stream;}
    auto emit=[&]() -> std::basic_ostream<C,Traits>& {
        std::basic_string<C,Traits> encoded;
        encoded.push_back(value.delimiter);
        for(std::size_t i=0;i<value.size;++i){
            const C c=value.data[i];
            if(Traits::eq(c,value.delimiter)||Traits::eq(c,value.escape))encoded.push_back(value.escape);
            encoded.push_back(c);
        }
        encoded.push_back(value.delimiter);
        if(encoded.size()>static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max())){
            stream.width(0);stream.setstate(std::ios_base::badbit);return stream;
        }
        return stream.__formatted(encoded.data(),static_cast<std::streamsize>(encoded.size()));
    };
#if defined(__cpp_exceptions)
    try{return emit();}catch(...){stream.width(0);stream.setstate(std::ios_base::badbit);return stream;}
#else
    return emit();
#endif
}

template<class C,class Traits,class Alloc>
std::basic_istream<C,Traits>& extract_quoted(std::basic_istream<C,Traits>& stream,
                                             quoted_string<C,Traits,Alloc> value) {
    C first{};
    if(!(stream>>first))return stream;
    if(!Traits::eq(first,value.delimiter)){
        stream.unget();
        return stream>>*value.value;
    }
    struct restore_flags {
        std::ios_base& stream;
        std::ios_base::fmtflags flags;
        ~restore_flags(){stream.flags(flags);}
    } restore{stream,stream.flags()};
    stream.unsetf(std::ios_base::skipws);
    auto read=[&]() -> std::basic_istream<C,Traits>& {
        value.value->clear();
        C character{};
        while(stream.get(character)){
            if(Traits::eq(character,value.escape)){
                if(!stream.get(character))return stream;
            }else if(Traits::eq(character,value.delimiter))return stream;
            value.value->push_back(character);
        }
        return stream;
    };
#if defined(__cpp_exceptions)
    try{return read();}catch(...){stream.setstate(std::ios_base::badbit);return stream;}
#else
    return read();
#endif
}

// The proxy types live here so argument-dependent lookup finds these operators
// when the manipulator is returned through the standard header or std module.
template<class C,class Traits>
std::basic_ostream<C,Traits>& operator<<(std::basic_ostream<C,Traits>& stream,quoted_output<C> value){
    return insert_quoted(stream,value);
}
template<class C,class StreamTraits,class TextTraits,class Alloc>
std::basic_ostream<C,StreamTraits>& operator<<(std::basic_ostream<C,StreamTraits>& stream,
                                               quoted_string<C,TextTraits,Alloc> value){
    return insert_quoted(stream,quoted_output<C>{value.value->data(),value.value->size(),value.delimiter,value.escape});
}
template<class C,class Traits,class Alloc>
std::basic_istream<C,Traits>& operator>>(std::basic_istream<C,Traits>& stream,quoted_string<C,Traits,Alloc> value){
    return extract_quoted(stream,value);
}
}

namespace std {
template<class C>
auto quoted(const C* text,C delimiter=C('"'),C escape=C('\\')){
    return cx::detail::streams::quoted_output<C>{text,text?char_traits<C>::length(text):0,delimiter,escape,text!=nullptr};
}
template<class C,class Traits,class Alloc>
auto quoted(const basic_string<C,Traits,Alloc>& text,C delimiter=C('"'),C escape=C('\\')){
    return cx::detail::streams::quoted_output<C>{text.data(),text.size(),delimiter,escape};
}
template<class C,class Traits,class Alloc>
auto quoted(basic_string<C,Traits,Alloc>& text,C delimiter=C('"'),C escape=C('\\')){
    return cx::detail::streams::quoted_string<C,Traits,Alloc>{std::addressof(text),delimiter,escape};
}
template<class C,class Traits>
auto quoted(basic_string_view<C,Traits> text,C delimiter=C('"'),C escape=C('\\')){
    return cx::detail::streams::quoted_output<C>{text.data(),text.size(),delimiter,escape};
}
}
