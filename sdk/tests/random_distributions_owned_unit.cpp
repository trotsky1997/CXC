// SPDX-License-Identifier: Apache-2.0
#include <cx/random_distributions.hpp>

#include <cassert>
#include <cstdint>
#include <limits>

namespace {
struct tiny_urbg {
    using result_type = std::uint32_t;
    result_type state = 1;
    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return 7; }
    result_type operator()() { state = (state * 5 + 1) & 7; return state; }
};
struct full_urbg {
    using result_type = std::uint32_t;
    result_type state = 0x12345678u;
    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return std::numeric_limits<result_type>::max(); }
    result_type operator()() { state = state * 1664525u + 1013904223u; return state; }
};
struct maximum32 {
    using result_type=std::uint32_t;
    static constexpr result_type min(){return 0;}
    static constexpr result_type max(){return std::numeric_limits<result_type>::max();}
    result_type operator()(){return max();}
};
struct maximum64 {
    using result_type=std::uint64_t;
    static constexpr result_type min(){return 0;}
    static constexpr result_type max(){return std::numeric_limits<result_type>::max();}
    result_type operator()(){return max();}
};
}

int main() {
    maximum32 words;
    std::uniform_int_distribution<std::uint64_t> wide_integer(0,std::numeric_limits<std::uint64_t>::max());
    assert(wide_integer(words)==std::numeric_limits<std::uint64_t>::max());
    maximum64 high;
    std::uniform_real_distribution<double> unit;
    const auto upper=unit(high);
    assert(upper>0.5&&upper<1.0);
    std::bernoulli_distribution half(0.5);
    assert(!half(high));
    tiny_urbg small;
    std::uniform_int_distribution<int> integers(-9, 13);
    for (int i = 0; i != 500; ++i) {
        const int x = integers(small);
        assert(x >= -9 && x <= 13);
    }
    std::uniform_int_distribution<std::uint32_t> full(0, std::numeric_limits<std::uint32_t>::max());
    full_urbg wide;
    (void)full(wide);
    const auto ip = std::uniform_int_distribution<int>::param_type(-2, 2);
    integers.param(ip);
    assert(integers.a() == -2 && integers.b() == 2);
    assert(integers.min() == -2 && integers.max() == 2);

    std::uniform_real_distribution<double> reals(-3.0, 4.0);
    for (int i = 0; i != 100; ++i) {
        const double x = reals(small);
        assert(x >= -3.0 && x < 4.0);
    }
    std::uniform_real_distribution<double>::param_type rp(2.0, 5.0);
    assert(reals(small, rp) >= 2.0 && reals(small, rp) < 5.0);

    std::bernoulli_distribution coin(0.0);
    assert(!coin(small));
    coin.param(std::bernoulli_distribution::param_type(1.0));
    assert(coin(small));

    std::normal_distribution<double> normal(5.0, 0.0);
    assert(normal(small) == 5.0);
    normal.param(std::normal_distribution<double>::param_type(0.0, 1.0));
    for (int i = 0; i != 50; ++i) {
        const double x = normal(small);
        assert(std::isfinite(x));
    }
    normal.reset();
    assert(normal.min() == -std::numeric_limits<double>::infinity());
    assert(normal.max() == std::numeric_limits<double>::infinity());
}
