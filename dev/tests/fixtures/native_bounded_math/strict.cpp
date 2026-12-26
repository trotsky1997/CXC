#include <cmath>
#include <cx/native_bounded_sine.hpp>
int main(){double result=0;return cx::rt::try_sine(0.5,result)&&result>0?42:1;}
