constexpr int f(int* p) {
    return match (p) { case { int& v } => v; case {} => -1; };
}
static_assert(f(nullptr) == -1);
int main() { int n=5; return f(&n)!=5; }
