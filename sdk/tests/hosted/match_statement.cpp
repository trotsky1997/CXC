constexpr int f(int n) {
    int sum = 0;
    for (int i = 0; i < n; ++i) {
        match (i) {
            case 0 => continue;
            case 1 => { sum += 2; }
            case 2 => sum += 3;
            case _ => break;
        }
        ++sum;
    }
    return sum;
}
static_assert(f(9) == 7);
int main() { return f(1); }
