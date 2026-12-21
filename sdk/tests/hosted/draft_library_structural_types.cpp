// P3861R1
#include <span>
#include <tuple>
#include <string_view>
template<auto Key> struct Token { static constexpr auto value = Key; };
inline constexpr char word[] = "cx";
inline constexpr int digits[] = {4,2};
using Name = Token<std::string_view{word, 2}>;
using Slice = Token<std::span{digits}>;
using Parts = Token<std::tuple{4,2}>;
static_assert(Name::value == "cx" && Slice::value[1] == 2 && std::get<0>(Parts::value) == 4);
int main() {return Slice::value.size() != Name::value.size();}
