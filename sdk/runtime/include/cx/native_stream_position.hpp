// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/mbstate.hpp>
#include <cx/native_char_traits.hpp>
#include <cstddef>

namespace std {
using streamoff = long;
using streamsize = ptrdiff_t;
template<class State> class fpos {
    streamoff offset_=0;
    State state_{};
public:
    fpos()=default;
    fpos(streamoff value) noexcept :offset_(value){}
    operator streamoff() const noexcept{return offset_;}
    State state() const noexcept{return state_;}
    void state(State value) noexcept{state_=value;}
    fpos& operator+=(streamoff n) noexcept{offset_+=n;return *this;}
    fpos& operator-=(streamoff n) noexcept{offset_-=n;return *this;}
    fpos operator+(streamoff n) const noexcept{auto copy=*this;copy+=n;return copy;}
    fpos operator-(streamoff n) const noexcept{auto copy=*this;copy-=n;return copy;}
    streamoff operator-(const fpos& other) const noexcept{return offset_-other.offset_;}
};
using streampos=fpos<mbstate_t>;
}
