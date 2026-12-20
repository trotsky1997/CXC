#include <print>
#include <format>
#include <string>
#include <vector>
#include <expected>
#include <ranges>
#include <algorithm>
std::expected<int,std::string> answer(){return 42;}
int main(){auto v=std::views::iota(0,5)|std::ranges::to<std::vector>();std::println("{}",*answer());return std::format("{}:{}",v.size(),*answer())!="5:42";}
