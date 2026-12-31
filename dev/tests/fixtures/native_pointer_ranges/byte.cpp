// SPDX-License-Identifier: Apache-2.0
#include <cstddef>
#include <concepts>
#include <type_traits>
#include <span>

using std::byte;
template<class T> concept Shiftable = requires(byte b,T n) { b<<n; b>>n; b<<=n; b>>=n; };
template<class T> concept Convertible = requires(byte b) {std::to_integer<T>(b);};
struct Explicit { explicit operator int() const; };
struct Implicit { operator int() const; };
static_assert(sizeof(byte)==1 && alignof(byte)==alignof(unsigned char));
static_assert(std::convertible_to<void,void> && !std::convertible_to<void,int>);
static_assert(!std::convertible_to<int,byte> && !std::convertible_to<byte,int>);
static_assert(std::convertible_to<int,double> && !std::convertible_to<int*,int>);
static_assert(!std::convertible_to<Explicit,int> && std::convertible_to<Implicit,int>);
static_assert(std::signed_integral<int> && !std::signed_integral<float>);
static_assert(std::unsigned_integral<unsigned> && !std::unsigned_integral<int>);
static_assert(Shiftable<int> && !Shiftable<float>);
static_assert(Convertible<unsigned> && !Convertible<double>);
static_assert(std::to_integer<unsigned>(~byte{0x01})==254);
static_assert(std::to_integer<int>(byte{0xf4}<<2)==0xd0);
static_assert(std::to_integer<int>(byte{0xf4}>>2)==0x3d);
int main(){
    byte data[]={byte{0x42},byte{0x80}};
    std::span<byte> bytes(data);
    byte& x=bytes[0];
    x|=byte{0x10};
    x&=byte{0xf2};
    x^=byte{0x40};
    x<<=1;
    x>>=1;
    if(std::to_integer<int>(x)!=18)return 1;
    return std::to_integer<int>(bytes[0])+std::to_integer<int>((bytes[1]>>3)|byte{8});
}
