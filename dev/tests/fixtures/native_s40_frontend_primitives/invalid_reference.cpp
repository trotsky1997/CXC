// SPDX-License-Identifier: Apache-2.0
#include <utility>
int main(){
    std::pair<const int&,const int&> dangling=std::make_pair(1,2);
    return dangling.first;
}
