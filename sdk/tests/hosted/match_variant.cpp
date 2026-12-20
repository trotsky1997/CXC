#include <variant>
#include <string>
using Data = std::variant<int, std::string, int>;
int f(const Data& payload) {
    return match (payload) {
        case { .index<2>: int n } => 2*n;
        case { int n } => n;
        case { std::string: const auto& text } => int(text.size());
        case _ => -1;
    };
}
int main() {
    Data s("abc"), a(std::in_place_index<0>, 4), b(std::in_place_index<2>, 8);
    return f(s)!=3 || f(a)!=4 || f(b)!=16 || !match(b, case { int n } if (n == 8));
}
