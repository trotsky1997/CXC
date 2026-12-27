// SPDX-License-Identifier: Apache-2.0
namespace model {struct Left { int member; };struct Right { int member; };}
bool compare(const model::Left& a,const model::Right& b){
    return a==b;
}
