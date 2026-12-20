template<int N> constexpr int f() {
    if constexpr (case 0 = N) return 7;
    else return 9;
}
static_assert(f<0>() == 7 && f<1>() == 9);
int main() { return f<2>()!=9; }
