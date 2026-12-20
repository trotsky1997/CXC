consteval bool is_positive(int n) { return match (n, case auto j if (j > 0)); }
static_assert(is_positive(3) && !is_positive(-1));
static_assert(match (5, case 2 or 5 or 7));
static_assert(!match (4, case 1 || 2));
int main() { int n = 0; return !match (++n, case 1) || n != 1; }
