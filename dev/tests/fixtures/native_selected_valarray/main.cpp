// SPDX-License-Identifier: Apache-2.0
#include <valarray>
#include <algorithm>
#include <type_traits>
int main(){
    static_assert(std::is_same<decltype(std::begin(std::declval<std::valarray<int>&>())),int*>::value);
    static_assert(std::is_same<decltype(std::begin(std::declval<const std::valarray<int>&>())),const int*>::value);
    static_assert(std::is_same<decltype(std::declval<const std::valarray<int>&>()[0]),const int&>::value);
    static_assert(std::is_same<decltype(std::begin(std::declval<std::valarray<bool>&>())),bool*>::value);
    std::valarray<int> empty;
    if(empty.size()!=0||std::begin(empty)!=nullptr||std::end(empty)!=nullptr)return 1;
    empty.resize(0);if(std::begin(empty)!=std::end(empty))return 2;
    std::valarray<int> values{1,2,3,4};
    if(values.size()!=4||values[0]!=1||values[3]!=4)return 3;
    values.resize(4,9);
    if(values[0]!=9||values[3]!=9)return 4;
    values.resize(6);
    if(values.size()!=6||values[0]!=0||values[5]!=0)return 5;
    // Actual vendor conversion protocol: resize then transform into
    // contiguous real values; copy through const free iterators.
    const int source[]={1,2,3,4,5,6};
    std::transform(source,source+6,std::begin(values),[](int x){return x+10;});
    int output[6]{};
    const auto& view=values;
    std::copy(std::begin(view),std::end(view),output);
    for(int i=0;i<6;++i)if(output[i]!=i+11)return 6;
    if(std::end(view)-std::begin(view)!=6)return 7;
    std::valarray<int> copy(values);
    copy[1]=42;
    if(values[1]!=12||copy[1]!=42||std::begin(copy)==std::begin(values))return 8;
    copy=values;
    if(copy[1]!=12||copy[5]!=16)return 9;
    auto* transferred=std::begin(copy);
    std::valarray<int> moved(std::move(copy));
    if(copy.size()!=0||std::begin(copy)!=nullptr||std::begin(moved)!=transferred)return 10;
    std::valarray<int> destination(2);
    destination=moved;
    if(destination.size()!=6||destination[5]!=16||std::begin(destination)==transferred)return 11;
    destination={42,17,9};
    if(destination.size()!=3||destination[0]!=42||destination[2]!=9)return 12;
    auto* prior=std::begin(destination);
    try{destination.resize(1048577);return 13;}
    catch(const std::bad_array_new_length&){}
    if(destination.size()!=3||destination[0]!=42||std::begin(destination)!=prior)return 14;
    destination=std::move(moved);
    if(moved.size()!=0||std::begin(destination)!=transferred||destination[5]!=16)return 20;
    destination.resize(0);
    if(destination.size()!=0||std::begin(destination)!=nullptr||std::end(destination)!=nullptr)return 15;
    std::valarray<bool> flags(3);
    if(flags[0]||flags[1]||flags[2])return 16;
    bool bits[]={true,false,true};
    std::copy(bits,bits+3,std::begin(flags));
    const auto& readonly_flags=flags;
    if(!readonly_flags[0]||readonly_flags[1]||!readonly_flags[2])return 17;
    *std::begin(flags)=false;if(flags[0])return 18;
    std::valarray<std::int64_t> signed_values{std::int64_t(-42),std::int64_t(17)};
    std::valarray<std::uint64_t> unsigned_values{std::uint64_t(42),std::uint64_t(0xffffffffffffffffULL)};
    std::valarray<double> real_values{1.5,-2.25};
    std::valarray<unsigned int> u32{42u,17u};
    if(signed_values[0]!=-42||unsigned_values[1]!=0xffffffffffffffffULL||
       real_values[0]!=1.5||real_values[1]!=-2.25||u32[0]!=42)return 19;
    return 42;
}
