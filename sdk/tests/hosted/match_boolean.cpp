constexpr int f(bool a) { return match (a) { case false => 2; case true => 5; }; }
static_assert(f(true) == 5 && f(false) == 2);
int main() { return f(true) - f(false) != 3; }
