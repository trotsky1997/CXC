#include <variant>
bool f(std::variant<int,long>& v) { return match(v, case { char c }); }
