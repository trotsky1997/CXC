// SPDX-License-Identifier: Apache-2.0
template<auto Member> struct Key {
    template<class T> static int get(const T& v) { return v.*Member; }
};
template<auto M> constexpr auto field() { return Key<M>{}; }
struct Item {
    int x, y;
    static constexpr auto keys() { return field<&Item::y>(); }
};
static_assert(!__is_same(Key<&Item::x>,Key<&Item::y>));
int main() {
    Item i{0,42};
    if (field<&Item::x>().get(i) != 0) return 1;
    return i.keys().get(i);
}
