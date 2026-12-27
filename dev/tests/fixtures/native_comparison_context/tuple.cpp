// SPDX-License-Identifier: Apache-2.0
#include <tuple>
namespace model {struct Left { int member; };struct Right { int member; };}
bool compare(const model::Left& a,const model::Right& b){
    return std::tie(a)==std::tie(b);
}
