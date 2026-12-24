// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"

int main(){
    std::ostringstream output;output<<std::setw(8)<<std::quoted(std::string_view("a b"));
    runtime_unit::expect(output.str()=="   \"a b\"");
    std::istringstream input(output.str());std::string text;input>>std::quoted(text);
    runtime_unit::expect(text=="a b"&&!input.fail());
    return runtime_unit::finish();
}
