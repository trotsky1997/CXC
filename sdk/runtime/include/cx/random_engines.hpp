// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <type_traits>
#include <vector>

namespace cx::detail::random_engines {

template<class U> using arithmetic_type = decltype(U{} + 0u);

template<class U> constexpr U add_mod(U x, U y, U m) noexcept {
    using A = arithmetic_type<U>;
    if (!m) return U(A(x) + A(y));
    return x >= m - y ? U(x - (m - y)) : U(x + y);
}

template<class U> constexpr U multiply_mod(U x, U y, U m) noexcept {
    using A = arithmetic_type<U>;
    if (!m) return U(A(x) * A(y));
    U result = 0;
    while (y) {
        if (y & 1) result = add_mod(result, x, m);
        y >>= 1;
        if (y) x = add_mod(x, x, m);
    }
    return result;
}

template<class U> constexpr U low_mask(std::size_t bits) noexcept {
    using A = arithmetic_type<U>;
    if (bits == 0) return U(0);
    if (bits >= std::numeric_limits<U>::digits) return U(~U(0));
    return U((A(1) << bits) - 1);
}

inline constexpr std::uint_least32_t mask32 = 0xffffffffu;

} // namespace cx::detail::random_engines

namespace std {

class seed_seq {
    vector<uint_least32_t> values_;
public:
    using result_type = uint_least32_t;

    seed_seq() noexcept = default;
    template<class InputIterator>
    seed_seq(InputIterator first, InputIterator last) {
        for (; first != last; ++first)
            values_.push_back(result_type(*first) & cx::detail::random_engines::mask32);
    }
    template<class T>
    seed_seq(initializer_list<T> values) : seed_seq(values.begin(), values.end()) {}
    seed_seq(const seed_seq&) = delete;
    seed_seq& operator=(const seed_seq&) = delete;

    template<class RandomAccessIterator>
    void generate(RandomAccessIterator first, RandomAccessIterator last) {
        using W = uint_least32_t;
        using Wide = unsigned long long;
        constexpr W mask = cx::detail::random_engines::mask32;
        const size_t n = static_cast<size_t>(last - first);
        if (!n) return;
        const size_t s = values_.size();
        for (size_t i = 0; i < n; ++i) first[i] = W(0x8b8b8b8bu);
        const size_t t = n >= 623 ? 11 : n >= 68 ? 7 : n >= 39 ? 5 : n >= 7 ? 3 : (n - 1) / 2;
        const size_t p = (n - t) / 2;
        const size_t q = p + t;
        const size_t m = s + 1 > n ? s + 1 : n;
        auto transform = [](W x) -> W { return (x ^ (x >> 27)) & mask; };
        for (size_t k = 0; k < m; ++k) {
            const size_t a = k % n, b = (k + p) % n, c = (k + q) % n;
            const W r1 = W(Wide(1664525) * transform(W(first[a] ^ first[b] ^ first[(k + n - 1) % n]))) & mask;
            W r2 = r1;
            if (k == 0) r2 = W(Wide(r1) + s) & mask;
            else if (k <= s) r2 = W(Wide(r1) + a + values_[k - 1]) & mask;
            else r2 = W(Wide(r1) + a) & mask;
            first[b] = W(Wide(first[b]) + r1) & mask;
            first[c] = W(Wide(first[c]) + r2) & mask;
            first[a] = r2;
        }
        for (size_t k = m; k < m + n; ++k) {
            const size_t a = k % n, b = (k + p) % n, c = (k + q) % n;
            const W r3 = W(Wide(1566083941u) * transform(W(first[a] + first[b] + first[(k + n - 1) % n]) & mask)) & mask;
            const W r4 = W(r3 - W(a)) & mask;
            first[b] = W(first[b] ^ r3) & mask;
            first[c] = W(first[c] ^ r4) & mask;
            first[a] = r4;
        }
    }
    size_t size() const noexcept { return values_.size(); }
    template<class OutputIterator>
    void param(OutputIterator dest) const {
        for (auto value : values_) *dest++ = value;
    }
};

template<class UIntType, UIntType a, UIntType c, UIntType m>
class linear_congruential_engine {
    static_assert(is_integral_v<UIntType> && is_unsigned_v<UIntType> && !is_same_v<UIntType, bool>);
    static_assert(m == 0 || (a < m && c < m));
    using U = UIntType;
    using A = cx::detail::random_engines::arithmetic_type<U>;
    U state_;

    static constexpr U normalize(U value) noexcept {
        if constexpr (m != 0) value %= m;
        if constexpr (c == 0) if (value == 0) value = 1;
        return value;
    }
    static constexpr U mul(U x, U y) noexcept {
        return cx::detail::random_engines::multiply_mod(x, y, m);
    }
    static constexpr U add(U x, U y) noexcept {
        return cx::detail::random_engines::add_mod(x, y, m);
    }
public:
    using result_type = U;
    static constexpr U multiplier = a, increment = c, modulus = m, default_seed = 1;

    explicit constexpr linear_congruential_engine(U value = default_seed) noexcept : state_(normalize(value)) {}
    template<class S> requires (!is_convertible<S, U>::value && !is_same_v<remove_cv_t<S>, linear_congruential_engine>)
    explicit linear_congruential_engine(S& seq) { seed(seq); }

    constexpr void seed(U value = default_seed) noexcept { state_ = normalize(value); }
    template<class S> requires (!is_convertible<S, U>::value)
    void seed(S& seq) {
        constexpr size_t bits = [] {
            if constexpr (m == 0) return size_t(numeric_limits<U>::digits);
            else {
                U v = m - 1;
                size_t n = 0;
                while (v) { ++n; v >>= 1; }
                return n;
            }
        }();
        constexpr size_t k = (bits + 31) / 32;
        uint_least32_t words[k + 3]{};
        seq.generate(words, words + k + 3);
        U value = 0;
        U radix = 1;
        for (unsigned i = 0; i < 32; ++i) radix = add(radix, radix);
        for (size_t i = k; i != 0; --i) {
            U digit = U(words[i + 2] & cx::detail::random_engines::mask32);
            if constexpr (m != 0) digit %= m;
            value = add(mul(value, radix), digit);
        }
        state_ = normalize(value);
    }
    static constexpr U min() noexcept { return c == 0 ? U(1) : U(0); }
    static constexpr U max() noexcept { return m == 0 ? U(~U(0)) : U(m - 1); }
    constexpr U operator()() noexcept {
        state_ = add(mul(a, state_), c);
        return state_;
    }
    constexpr void discard(unsigned long long count) noexcept {
        while (count--) (*this)();
    }
    friend constexpr bool operator==(const linear_congruential_engine&, const linear_congruential_engine&) = default;
};

using minstd_rand0 = linear_congruential_engine<uint_fast32_t, 16807, 0, 2147483647>;
using minstd_rand = linear_congruential_engine<uint_fast32_t, 48271, 0, 2147483647>;

template<class UIntType, size_t w, size_t n, size_t m, size_t r,
         UIntType a, size_t u, UIntType d, size_t s, UIntType b,
         size_t t, UIntType c, size_t l, UIntType f>
class mersenne_twister_engine {
    static_assert(is_integral_v<UIntType> && is_unsigned_v<UIntType> && !is_same_v<UIntType, bool>);
    static_assert(w >= 3 && w <= numeric_limits<UIntType>::digits && n >= 2 && m > 0 && m <= n && r <= w);
    static_assert(u <= w && s <= w && t <= w && l <= w);
    using U = UIntType;
    using A = cx::detail::random_engines::arithmetic_type<U>;
    static constexpr U word_mask = cx::detail::random_engines::low_mask<U>(w);
    static constexpr U lower_mask = cx::detail::random_engines::low_mask<U>(r);
    static constexpr U upper_mask = U(word_mask ^ lower_mask);
    static_assert(a <= word_mask && b <= word_mask && c <= word_mask && d <= word_mask && f <= word_mask);
    U state_[n]{};
    size_t index_ = n;

    constexpr void twist() noexcept {
        for (size_t i = 0; i < n; ++i) {
            const U y = U((state_[i] & upper_mask) | (state_[(i + 1) % n] & lower_mask));
            state_[i] = U((state_[(i + m) % n] ^ (y >> 1) ^ ((y & 1) ? a : U(0))) & word_mask);
        }
        index_ = 0;
    }
    static constexpr U shift_right(U x, size_t amount) noexcept {
        return amount >= w ? U(0) : U(x >> amount);
    }
    static constexpr U shift_left(U x, size_t amount) noexcept {
        return amount >= w ? U(0) : U((A(x) << amount) & word_mask);
    }
public:
    using result_type = U;
    static constexpr size_t word_size = w, state_size = n, shift_size = m, mask_bits = r;
    static constexpr U xor_mask = a;
    static constexpr size_t tempering_u = u, tempering_s = s, tempering_t = t, tempering_l = l;
    static constexpr U tempering_d = d, tempering_b = b, tempering_c = c, initialization_multiplier = f;
    static constexpr U default_seed = 5489u;

    explicit constexpr mersenne_twister_engine(U value = default_seed) noexcept { seed(value); }
    template<class S> requires (!is_convertible<S, U>::value && !is_same_v<remove_cv_t<S>, mersenne_twister_engine>)
    explicit mersenne_twister_engine(S& seq) { seed(seq); }

    constexpr void seed(U value = default_seed) noexcept {
        state_[0] = U(value & word_mask);
        for (size_t i = 1; i < n; ++i) {
            const U prev = state_[i - 1];
            state_[i] = U((A(f) * A(prev ^ (prev >> (w - 2))) + A(i)) & word_mask);
        }
        index_ = n;
    }
    template<class S> requires (!is_convertible<S, U>::value)
    void seed(S& seq) {
        constexpr size_t k = (w + 31) / 32;
        uint_least32_t words[n * k]{};
        seq.generate(words, words + n * k);
        for (size_t i = 0; i < n; ++i) {
            U value = 0;
            for (size_t j = 0; j < k; ++j) {
                const size_t shift = j * 32;
                value = U(value | U(A(words[i * k + j] & cx::detail::random_engines::mask32) << shift));
            }
            state_[i] = U(value & word_mask);
        }
        bool zero = (state_[0] & upper_mask) == 0;
        for (size_t i = 1; i < n; ++i) if (state_[i] != 0) zero = false;
        if (zero) state_[0] = U(A(1) << (w - 1));
        index_ = n;
    }
    static constexpr U min() noexcept { return 0; }
    static constexpr U max() noexcept { return word_mask; }
    constexpr U operator()() noexcept {
        if (index_ == n) twist();
        U y = state_[index_++];
        y = U(y ^ (shift_right(y, u) & d));
        y = U(y ^ (shift_left(y, s) & b));
        y = U(y ^ (shift_left(y, t) & c));
        y = U(y ^ shift_right(y, l));
        return U(y & word_mask);
    }
    constexpr void discard(unsigned long long count) noexcept {
        while (count--) (*this)();
    }
    friend constexpr bool operator==(const mersenne_twister_engine& lhs,
                                     const mersenne_twister_engine& rhs) noexcept {
        if (lhs.index_ == rhs.index_) {
            bool same = true;
            for (size_t i = 0; i < n; ++i) if (lhs.state_[i] != rhs.state_[i]) same = false;
            if (same) return true;
        }
        auto x = lhs;
        auto y = rhs;
        for (size_t i = 0; i < n; ++i) if (x() != y()) return false;
        return true;
    }
};

using mt19937 = mersenne_twister_engine<uint_fast32_t, 32, 624, 397, 31,
    0x9908b0dfu, 11, 0xffffffffu, 7, 0x9d2c5680u, 15, 0xefc60000u, 18, 1812433253u>;
using mt19937_64 = mersenne_twister_engine<uint_fast64_t, 64, 312, 156, 31,
    0xb5026f5aa96619e9ULL, 29, 0x5555555555555555ULL, 17, 0x71d67fffeda60000ULL,
    37, 0xfff7eee000000000ULL, 43, 6364136223846793005ULL>;
using default_random_engine = minstd_rand0;

} // namespace std
