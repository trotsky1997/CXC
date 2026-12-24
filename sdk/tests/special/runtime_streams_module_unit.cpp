// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main(){
    std::ostringstream output;output<<std::hex<<std::showbase<<42<<' '<<std::string_view("text");
    runtime_unit::expect(output.str()=="0x2a text");
    std::istringstream input(std::string("42 1.5 line\n"));int number=0;double scalar=0;std::string text;
    input>>number>>scalar>>text;
    runtime_unit::expect(number==42&&scalar==1.5&&text=="line");
    std::stringstream both(std::string("abc"));both.seekp(1);both.put('X');both.seekg(0);
    runtime_unit::expect(both.get()=='a'&&both.str()=="aXc");
    runtime_unit::expect(std::cin.rdbuf()!=nullptr&&std::cout.rdbuf()!=nullptr);
    return runtime_unit::finish();
}
