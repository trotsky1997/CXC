constexpr int f(int x) {
    return match (x) { case 0 => 42; case _ => 1; };
}
static_assert(f(0) == 42 && f(7) == 1);
constexpr int match(int a) { return a + 1; }
static_assert(match(3) == 4);
int main() { return f(0) != 42; }
