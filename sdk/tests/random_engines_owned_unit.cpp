// SPDX-License-Identifier: Apache-2.0
#include <cx/random_engines.hpp>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace {

struct generated_words {
    std::uint_least32_t initial;
    template<class It> void generate(It first, It last) {
        auto value = initial;
        while (first != last) {
            *first++ = value;
            value = (value + 1) & 0xffffffffu;
        }
    }
};

struct zero_words {
    template<class It> void generate(It first, It last) {
        while (first != last) *first++ = 0;
    }
};

constexpr bool lcg_constant_evaluation() {
    std::minstd_rand0 engine;
    if (engine() != 16807 || engine() != 282475249 || engine() != 1622650073) return false;
    engine.seed(0);
    if (engine() != 16807) return false;
    auto copy = engine;
    engine.discard(17);
    for (int i = 0; i < 17; ++i) copy();
    return engine == copy;
}

static_assert(lcg_constant_evaluation());
static_assert(std::minstd_rand0::min() == 1);
static_assert(std::minstd_rand::max() == 2147483646);
static_assert(std::mt19937::min() == 0 && std::mt19937::max() == 0xffffffffu);
static_assert(std::mt19937_64::max() == 0xffffffffffffffffULL);
static_assert(!std::is_copy_constructible_v<std::seed_seq>);
static_assert(!std::is_copy_assignable_v<std::seed_seq>);

bool standard_sequences() {
    std::minstd_rand0 a;
    std::minstd_rand b;
    std::mt19937 c;
    std::mt19937_64 d;
    for (int i = 0; i < 9999; ++i) { a(); b(); c(); d(); }
    return a() == 1043618065 && b() == 399268537 && c() == 4123659995u && d() == 9981545732273789042ULL;
}

template<class Engine> bool reseed_and_discard() {
    Engine a(12345), b(12345);
    if (a != b) return false;
    a.discard(0);
    if (a != b) return false;
    a.discard(1300);
    for (int i = 0; i < 1300; ++i) b();
    if (a != b || a() != b()) return false;
    a.seed(9876);
    b = Engine(9876);
    if (a != b) return false;
    a.seed();
    b = Engine();
    return a == b && a() == b();
}

template<class Engine> bool sequence_seeded() {
    std::seed_seq first{1u, 2u, 3u, 4u};
    std::seed_seq second{1u, 2u, 3u, 4u};
    Engine a(first), b(second);
    if (a != b) return false;
    for (int i = 0; i < 700; ++i) if (a() != b()) return false;
    a.seed(first);
    b.seed(second);
    if (a != b) return false;
    generated_words x{42}, y{42};
    a.seed(x);
    Engine c(y);
    if (a != c) return false;
    zero_words z;
    a.seed(z);
    Engine zero(z);
    return a == zero && a() == zero();
}

bool seed_sequence_interface() {
    const int input[] = {-1, 0, 1, 42};
    std::seed_seq seq(input, input + 4);
    if (seq.size() != 4) return false;
    std::uint_least32_t params[4]{};
    seq.param(params);
    if (params[0] != 0xffffffffu || params[1] != 0 || params[2] != 1 || params[3] != 42) return false;
    std::seed_seq restored(params, params + 4);
    std::uint_least32_t a[700]{}, b[700]{};
    seq.generate(a, a);
    seq.generate(a, a + 700);
    restored.generate(b, b + 700);
    for (int i = 0; i < 700; ++i) if (a[i] != b[i]) return false;
    std::seed_seq empty;
    if (empty.size() != 0) return false;
    empty.param(params);
    for (std::size_t n = 1; n <= 70; ++n) {
        empty.generate(a, a + n);
        empty.generate(b, b + n);
        for (std::size_t i = 0; i < n; ++i) if (a[i] != b[i]) return false;
    }
    std::seed_seq single{7};
    single.generate(a, a + 1);
    return a[0] <= 0xffffffffu;
}

bool mt_initial_outputs() {
    std::mt19937 a;
    constexpr std::uint_least32_t expected32[] = {
        3499211612u, 581869302u, 3890346734u, 3586334585u, 545404204u
    };
    for (auto value : expected32) if (a() != value) return false;
    std::mt19937_64 b;
    constexpr unsigned long long expected64[] = {
        14514284786278117030ULL, 4620546740167642908ULL,
        13109570281517897720ULL, 17462938647148434322ULL, 355488278567739596ULL
    };
    for (auto value : expected64) if (b() != value) return false;
    return true;
}

} // namespace

int main() {
    if (!standard_sequences()) return 1;
    if (!mt_initial_outputs()) return 2;
    if (!reseed_and_discard<std::minstd_rand0>() || !reseed_and_discard<std::minstd_rand>() ||
        !reseed_and_discard<std::mt19937>() || !reseed_and_discard<std::mt19937_64>()) return 3;
    if (!seed_sequence_interface()) return 4;
    if (!sequence_seeded<std::minstd_rand0>() || !sequence_seeded<std::minstd_rand>() ||
        !sequence_seeded<std::mt19937>() || !sequence_seeded<std::mt19937_64>()) return 5;
    return 0;
}
