// SPDX-License-Identifier: Apache-2.0
#include <cx/type_identity_patterns.hpp>
// Actual string_view category pattern: qualified member type detection.
struct Present {using comparison_category=int;};
struct Missing {};
template<class T,class=void> struct Category {static int chosen(){return 1;}};
template<class T> struct Category<T,cx::rt::void_t<typename T::comparison_category>> {static int chosen(){return 2;}};
// Actual REPL scalar kind pattern: qualified enum member expression detection.
enum class KindPresent:unsigned char {Wanted=7};
enum class KindMissing:unsigned char {Other=7};
template<class T,class=void> struct Kind {static bool matches(T){return false;}};
template<class T> struct Kind<T,cx::rt::void_t<decltype(T::Wanted)>> {static bool matches(T value){return value==T::Wanted;}};
int main(){
    if(Category<Present>::chosen()!=2||Category<Missing>::chosen()!=1)return 1;
    if(!Kind<KindPresent>::matches(KindPresent::Wanted)||Kind<KindMissing>::matches(KindMissing::Other))return 2;
    return 42;
}
