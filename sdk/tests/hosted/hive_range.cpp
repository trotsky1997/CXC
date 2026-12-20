#include <hive>
#include <ranges>
#include <array>
#include <string>
#include <string_view>
static_assert(std::ranges::bidirectional_range<std::hive<int>>);
int main(){
    std::array<int,5> values={2,6,1,1,4};
    std::hive v(std::from_range,values,std::hive_limits(3,17));
    if(v.block_capacity_limits().max!=17 ||v.size()!=5)return 1;
    v.assign_range(std::views::iota(0,5));
    if(std::erase_if(v,[](int i){return i%2==0;})!=3)return 2;
    v.insert_range(values);
    v.reshape({3,15});
    v.shrink_to_fit();
    if (v.size()!=7 || v.block_capacity_limits().max!=15)return 3;
    std::hive<std::string> words{"aa","bb","aa"};
    return std::erase(words,std::string_view("aa"))!=2;
}
