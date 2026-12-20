enum class E { a, b, c };
int f(E c) { return match (c) { using enum E; case a or b => 1; case _ => 2; }; }
int main() { return f(E::a) != 1 || f(E::c) != 2; }
