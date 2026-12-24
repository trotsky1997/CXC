// SPDX-License-Identifier: Apache-2.0
#include <mdspan>
#include <array>
#include <exception>
#include <limits>
#include <cx/freestanding.hpp>
[[noreturn]] static void rejected(){cx::rt::println("rejected");cxcrt_exit(0);}
int main(int argc,char** argv){
    if(argc!=2)return 1;
    std::set_terminate(rejected);
    switch(argv[1][0]){
    case 'n':{std::dextents<int,1> invalid(-1);break;}
    case 's':{std::extents<int,2,std::dynamic_extent> invalid(3,4);break;}
    case 'c':{std::dextents<unsigned,1> large(300);std::dextents<unsigned char,1> narrowed(large);break;}
    case 'p':{std::dextents<unsigned short,2> shape(300,300);std::layout_right::mapping<decltype(shape)> overflow(shape);break;}
    case 'i':{int data[6]{};std::mdspan view(data,2,3);static_cast<void>(view[2,0]);break;}
    case 'a':{using E=std::extents<int,2,3>;std::layout_stride::mapping<E> alias(E{},std::array<int,2>{1,1});break;}
    case 'z':{using E=std::extents<int,2,3>;std::layout_stride::mapping<E> zero(E{},std::array<int,2>{3,0});break;}
    case 'r':{using E=std::extents<unsigned char,2,2>;std::layout_stride::mapping<E> overflow(E{},std::array<unsigned,2>{255,1});break;}
    case 'l':{
        using E=std::extents<int,2,3>;
        std::layout_stride::mapping<E> padded(E{},std::array<int,2>{5,1});
        std::layout_right::mapping<E> invalid(padded);break;
    }
    case 'e':{std::dextents<int,2> shape(2,3);static_cast<void>(shape.extent(2));break;}
    case 'v':{std::mdspan<int,std::extents<std::size_t>> invalid(nullptr);break;}
    case 'b':{
        int data=0;
        std::mdspan<int,std::dextents<std::size_t,1>> invalid(&data,std::size_t(__PTRDIFF_MAX__/sizeof(int))+1);break;
    }
    case 't':{
        using E=std::dextents<std::size_t,3>;
        E shape(0,std::numeric_limits<std::size_t>::max(),std::numeric_limits<std::size_t>::max());
        std::layout_right::mapping<E> empty(shape);static_cast<void>(empty.stride(0));break;
    }
    }
    return 2;
}
