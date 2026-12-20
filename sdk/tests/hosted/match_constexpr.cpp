template<int N> constexpr int f() {
    return match constexpr (N) {
        case 0 => 42;
        case _ => N * 2;
    };
}
static_assert(f<0>() == 42 && f<3>() == 6);
int main() { return f<2>() != 4; }
