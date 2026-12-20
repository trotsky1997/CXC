struct S { S() = default; private: S(S const&) = default; };
int main() { S s; return match(s,case S); }
