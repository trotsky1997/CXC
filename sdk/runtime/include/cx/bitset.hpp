// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/bitset.hpp is freestanding. Use <bitset> in hosted programs."
#endif
#ifndef _GLIBCXX_BITSET
#define _GLIBCXX_BITSET 1

#include <bit>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <string>
#include <string_view>

namespace std {
template<size_t N>
class bitset {
    using word_type = uint64_t;
    static constexpr size_t word_bits = 64;
    // Avoid N+63, which can overflow for a representable template argument.
    static constexpr size_t word_count = N / word_bits + (N % word_bits != 0);
    // A zero-size bitset has no logical words. The sentinel is never exposed.
    word_type words_[word_count ? word_count : 1]{};

    [[noreturn]] static void failure() noexcept { std::terminate(); }
    static constexpr void require_position(size_t position) {
        if (position >= N) failure();
    }
    static constexpr word_type mask(size_t position) noexcept {
        return word_type(1) << (position % word_bits);
    }
    constexpr bool read(size_t position) const noexcept {
        return (words_[position / word_bits] & mask(position)) != 0;
    }
    constexpr void write(size_t position, bool value) noexcept {
        auto& word = words_[position / word_bits];
        if (value) word |= mask(position);
        else word &= ~mask(position);
    }
    constexpr void trim() noexcept {
        if constexpr (N % word_bits)
            words_[word_count - 1] &= (word_type(1) << (N % word_bits)) - 1;
    }
    template<class UInt>
    constexpr UInt to_integer() const {
        constexpr size_t width = numeric_limits<UInt>::digits;
        for (size_t i = width; i < N; ++i)
            if (read(i)) failure();
        UInt result = 0;
        const size_t used = N < width ? N : width;
        for (size_t i = 0; i < used; ++i)
            if (read(i)) result |= UInt(1) << i;
        return result;
    }
    template<class Char, class Traits>
    constexpr void assign_text(const Char* text, size_t length, size_t position,
        size_t count, Char zero, Char one) {
        if (position > length || (length && !text)) failure();
        const auto available = length - position;
        const auto selected = count < available ? count : available;
        const auto used = N < selected ? N : selected;
        // Check the whole selected slice, including characters beyond N.
        // Only its first min(N, selected) characters contribute bit values.
        for (size_t i = 0; i < selected; ++i) {
            const auto character = text[position + i];
            const bool is_zero = Traits::eq(character, zero);
            if (!is_zero && !Traits::eq(character, one)) failure();
            if (i < used && !is_zero) write(used - 1 - i, true);
        }
    }

public:
    class reference {
        friend class bitset;
        word_type* word_;
        word_type mask_;
        constexpr reference(word_type& word, word_type bit) noexcept : word_(&word), mask_(bit) {}
    public:
        constexpr reference(const reference&) noexcept = default;
        constexpr ~reference() = default;
        constexpr reference& operator=(bool value) noexcept {
            if (value) *word_ |= mask_; else *word_ &= ~mask_;
            return *this;
        }
        constexpr reference& operator=(const reference& other) noexcept {
            return *this = static_cast<bool>(other);
        }
        constexpr operator bool() const noexcept { return (*word_ & mask_) != 0; }
        constexpr bool operator~() const noexcept { return !static_cast<bool>(*this); }
        constexpr reference& flip() noexcept { *word_ ^= mask_; return *this; }
    };

    constexpr bitset() noexcept = default;
    constexpr bitset(unsigned long long value) noexcept {
        for (size_t i = 0; i < word_count; ++i) {
            words_[i] = static_cast<word_type>(value);
            if constexpr (numeric_limits<unsigned long long>::digits > word_bits)
                value >>= word_bits % numeric_limits<unsigned long long>::digits;
            else value = 0;
        }
        trim();
    }
    template<class Char, class Traits, class Allocator>
    constexpr explicit bitset(const basic_string<Char, Traits, Allocator>& text,
        typename basic_string<Char, Traits, Allocator>::size_type position = 0,
        typename basic_string<Char, Traits, Allocator>::size_type count = basic_string<Char, Traits, Allocator>::npos,
        Char zero = Char('0'), Char one = Char('1')) {
        assign_text<Char, Traits>(text.data(), text.size(), position, count, zero, one);
    }
    // The direct view form is also usable without constructing an owning string.
    template<class Char, class Traits>
    constexpr explicit bitset(basic_string_view<Char, Traits> text,
        typename basic_string_view<Char, Traits>::size_type position = 0,
        typename basic_string_view<Char, Traits>::size_type count = basic_string_view<Char, Traits>::npos,
        Char zero = Char('0'), Char one = Char('1')) {
        assign_text<Char, Traits>(text.data(), text.size(), position, count, zero, one);
    }
    template<class Char>
    constexpr explicit bitset(const Char* text, size_t count = basic_string_view<Char>::npos,
        Char zero = Char('0'), Char one = Char('1')) {
        if (count == basic_string_view<Char>::npos) {
            if (!text) failure();
            count = char_traits<Char>::length(text);
        }
        assign_text<Char, char_traits<Char>>(text, count, 0, count, zero, one);
    }

    constexpr bitset& operator&=(const bitset& other) noexcept {
        for (size_t i = 0; i < word_count; ++i) words_[i] &= other.words_[i];
        return *this;
    }
    constexpr bitset& operator|=(const bitset& other) noexcept {
        for (size_t i = 0; i < word_count; ++i) words_[i] |= other.words_[i];
        return *this;
    }
    constexpr bitset& operator^=(const bitset& other) noexcept {
        for (size_t i = 0; i < word_count; ++i) words_[i] ^= other.words_[i];
        return *this;
    }
    constexpr bitset& operator<<=(size_t shift) noexcept {
        if (shift >= N) return reset();
        if (!shift) return *this;
        const auto whole = shift / word_bits, part = shift % word_bits;
        for (size_t destination = word_count; destination-- > 0;) {
            word_type value = 0;
            if (destination >= whole) {
                const auto source = destination - whole;
                value = words_[source] << part;
                if (part && source) value |= words_[source - 1] >> (word_bits - part);
            }
            words_[destination] = value;
        }
        trim();
        return *this;
    }
    constexpr bitset& operator>>=(size_t shift) noexcept {
        if (shift >= N) return reset();
        if (!shift) return *this;
        const auto whole = shift / word_bits, part = shift % word_bits;
        for (size_t destination = 0; destination < word_count; ++destination) {
            word_type value = 0;
            if (whole < word_count - destination) {
                const auto source = destination + whole;
                value = words_[source] >> part;
                if (part && source + 1 < word_count)
                    value |= words_[source + 1] << (word_bits - part);
            }
            words_[destination] = value;
        }
        trim();
        return *this;
    }
    constexpr bitset operator<<(size_t shift) const noexcept { auto result = *this; result <<= shift; return result; }
    constexpr bitset operator>>(size_t shift) const noexcept { auto result = *this; result >>= shift; return result; }
    constexpr bitset& set() noexcept {
        for (size_t i = 0; i < word_count; ++i) words_[i] = ~word_type(0);
        trim(); return *this;
    }
    constexpr bitset& set(size_t position, bool value = true) {
        require_position(position); write(position, value); return *this;
    }
    constexpr bitset& reset() noexcept {
        for (size_t i = 0; i < word_count; ++i) words_[i] = 0;
        return *this;
    }
    constexpr bitset& reset(size_t position) { return set(position, false); }
    constexpr bitset& flip() noexcept {
        for (size_t i = 0; i < word_count; ++i) words_[i] = ~words_[i];
        trim(); return *this;
    }
    constexpr bitset& flip(size_t position) {
        require_position(position); words_[position / word_bits] ^= mask(position); return *this;
    }
    constexpr bitset operator~() const noexcept { auto result = *this; result.flip(); return result; }
    constexpr bool operator[](size_t position) const noexcept { require_position(position); return read(position); }
    constexpr reference operator[](size_t position) noexcept {
        require_position(position); return {words_[position / word_bits], mask(position)};
    }
    constexpr bool test(size_t position) const { require_position(position); return read(position); }
    constexpr unsigned long to_ulong() const { return to_integer<unsigned long>(); }
    constexpr unsigned long long to_ullong() const { return to_integer<unsigned long long>(); }
    template<class Char = char, class Traits = char_traits<Char>, class Allocator = allocator<Char>>
    constexpr basic_string<Char, Traits, Allocator> to_string(Char zero = Char('0'), Char one = Char('1')) const {
        basic_string<Char, Traits, Allocator> result(N, zero);
        for (size_t i = 0; i < N; ++i) if (read(i)) result[N - 1 - i] = one;
        return result;
    }
    constexpr size_t count() const noexcept {
        size_t result = 0;
        for (size_t i = 0; i < word_count; ++i) result += static_cast<size_t>(std::popcount(words_[i]));
        return result;
    }
    constexpr size_t size() const noexcept { return N; }
    constexpr bool operator==(const bitset& other) const noexcept {
        for (size_t i = 0; i < word_count; ++i) if (words_[i] != other.words_[i]) return false;
        return true;
    }
    constexpr bool all() const noexcept { return count() == N; }
    constexpr bool any() const noexcept {
        for (size_t i = 0; i < word_count; ++i) if (words_[i]) return true;
        return false;
    }
    constexpr bool none() const noexcept { return !any(); }
};

template<size_t N> constexpr bitset<N> operator&(const bitset<N>& left, const bitset<N>& right) noexcept {
    auto result = left; result &= right; return result;
}
template<size_t N> constexpr bitset<N> operator|(const bitset<N>& left, const bitset<N>& right) noexcept {
    auto result = left; result |= right; return result;
}
template<size_t N> constexpr bitset<N> operator^(const bitset<N>& left, const bitset<N>& right) noexcept {
    auto result = left; result ^= right; return result;
}
}
#endif
