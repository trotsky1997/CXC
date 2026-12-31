// SPDX-License-Identifier: Apache-2.0
#include <vector>
// Exact earliest nondependent vector<bool> member use candidate after
// actual vendor JSON filesystem conversion, with the dependent enclosing
// BasicJsonType expression unchanged in shape. Never instantiate it here.
template<typename BasicJsonType>
void construct(BasicJsonType& j,const std::vector<bool>& arr){
    j.m_data.m_value.array->reserve(arr.size());
}
int main(){return 42;}
