#include <any>
int f(std::any& v) { return match (v) { case { int& n } => ++n; case _ => -1; }; }
int main() { std::any a(4), b; return f(a) != 5 || f(b) != -1 || std::any_cast<int>(a) != 5; }
