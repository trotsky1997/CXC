// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main(){
    {
        std::ofstream output("cx-fstream-module.tmp",std::ios::binary|std::ios::trunc);
        output<<"value "<<42<<'\n';output.close();runtime_unit::expect(!output.fail());
    }
    std::ifstream input("cx-fstream-module.tmp",std::ios::binary);std::string text;int number=0;
    input>>text>>number;runtime_unit::expect(text=="value"&&number==42);
    auto moved=std::move(input);runtime_unit::expect(!input.is_open()&&moved.is_open());
    moved.clear();moved.seekg(0);runtime_unit::expect(moved.get()=='v');
    moved.close();runtime_unit::expect(!moved.is_open());
    return runtime_unit::finish();
}
