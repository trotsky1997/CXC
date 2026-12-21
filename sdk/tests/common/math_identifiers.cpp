#define CAT_I(a, b) a##b
#define CAT(a, b) CAT_I(a,b)
#define CONST(name, v) constexpr int name = v
CONST(∂x, 10);
CONST(∇y, 12);
CONST(Δone₁, 15);
CONST(∞, 5);
static_assert(\u2202x + ∇y + CAT(Δ,one₁) + \u221E == 42);
constexpr unsigned long long operator""_m²(unsigned long long n){ return n * n; }
static_assert(4_m² == 16);
int main() { return ∂x + \u2207y + Δone₁ + ∞ != 42; }
