constexpr int f(int x) {
    return match (int b = 2; x + b) -> long {
        case int n if (int a = n * 2; a > 8) => a;
        case 1 or 2 => 4;
        case _ => 0;
    };
}
static_assert(f(4) == 12 && f(-1) == 4 && f(1) == 0);
int main() { return f(1); }
