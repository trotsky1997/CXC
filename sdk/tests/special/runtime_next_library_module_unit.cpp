// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
std::generator<int> numbers(){co_yield 2;co_yield 3;}
int main(){
    std::complex<double> complex(3,4);
    runtime_unit::expect(std::norm(complex)==25&&std::conj(complex).imag()==-4);
    std::minstd_rand0 engine;
    runtime_unit::expect(engine()==16807);
    std::uniform_int_distribution<int> distribution(7,7);
    runtime_unit::expect(distribution(engine)==7);
    auto callable=[value=1](int input)mutable{return value+=input;};
    std::function_ref<int(int)> reference(callable);
    runtime_unit::expect(reference(2)==3);
    std::copyable_function<int(int)> owning=callable;
    auto copy=owning;runtime_unit::expect(owning(1)==4&&copy(2)==5);
    std::indirect<int> indirect(std::in_place,7);
    auto independent=indirect;*independent=8;
    runtime_unit::expect(*indirect==7&&*independent==8);
    std::valarray<int> values{1,2,3};auto doubled=values*2;
    runtime_unit::expect(doubled.sum()==12);
    int total=0;for(int value:numbers())total+=value;
    runtime_unit::expect(total==5);
    return runtime_unit::finish();
}
