// SPDX-License-Identifier: Apache-2.0
#include <string_view>
constexpr std::string_view text("abc");
constexpr auto tail=text.substr(1,1);
constexpr auto zero=std::string_view{}.substr();
static_assert(tail.size()==1&&tail[0]=='b'&&zero.empty());
constexpr int answer=tail[0]-'b'+42;
int main(){return answer;}
