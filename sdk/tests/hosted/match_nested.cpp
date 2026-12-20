constexpr int f(int a, int b) {
    return match (a) {
        case 1 => match (b) { case 2 => 42; case _ => 1; };
        case _ => 9;
    };
}
static_assert(f(1, 2) == 42 && f(1, 0) == 1 && f(2, 2) == 9);
int main() { return f(1, 2) != 42; }
