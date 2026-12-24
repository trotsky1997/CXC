// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    int storage[8]={};
    std::mdspan<int,std::extents<std::size_t,2,3>> packed(storage);
    packed[1,2]=21;
    if(storage[5]!=21 || packed.size()!=6 || packed.stride(0)!=3)return 1;
    std::dextents<std::size_t,2> extents(2,3);
    std::layout_stride::mapping<decltype(extents)> mapping(extents,std::array<std::size_t,2>{4,1});
    std::mdspan<int,decltype(extents),std::layout_stride> padded(storage,mapping);
    padded[1,2]=42;
    if(storage[6]!=42 || padded.required_span_size()!=7 || padded.is_exhaustive())return 2;
    int value=0;
    std::mdspan<int,std::extents<std::size_t>> scalar(&value);scalar()=7;
    return scalar.size()==1 && value==7?0:3;
}
