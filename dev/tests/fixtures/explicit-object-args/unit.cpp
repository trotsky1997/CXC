// SPDX-License-Identifier: Apache-2.0
struct Accumulator {
    int base;
    template<class Self, class N> constexpr int add(this Self&& self, N n) {
        return self.base + n;
    }
    template<class Self, class... Args> constexpr int operator()(this Self&& self, Args... args) {
        return self.base + (0 + ... + args);
    }
};
static_assert(Accumulator{3}.add(5)==8);
static_assert(Accumulator{4}()==4);
static_assert(Accumulator{7}(3,4,5)==19);
extern "C" int receiver_probe(int n) {
    const Accumulator x{n}; return x.add(2) + x(3,4);
}
