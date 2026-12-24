// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    std::function<int(int)> twice=[](int n){return n*2;};
    std::deque<int> work{1,2,3};
    work.push_front(0);work.push_back(4);
    int total=0;
    for(int n:work)total+=twice(n);
    if(total!=20 || work.front()!=0 || work.back()!=4)return 1;
    auto copied=twice;
    twice=nullptr;
    if(twice || copied(3)!=6)return 2;
    auto collected=std::ranges::to<std::deque<int>>(std::views::iota(2,5));
    return collected.size()==3 && collected[0]==2?0:3;
}
