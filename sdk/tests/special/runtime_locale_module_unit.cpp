// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main(){
    std::locale classic("C");
    runtime_unit::expect(std::has_facet<std::ctype<char>>(classic)&&std::isalpha('x',classic));
    runtime_unit::expect(std::use_facet<std::numpunct<wchar_t>>(classic).truename()==L"true");
    runtime_unit::expect(classic(std::string("a"),std::string("b")));
    std::bad_cast missing;runtime_unit::expect(missing.what()[0]!=0);
    std::ostringstream output;output.imbue(classic);output<<std::boolalpha<<true;
    runtime_unit::expect(output.str()=="true"&&output.getloc()==classic&&output.rdbuf()->getloc()==classic);
    runtime_unit::expect(std::format(classic,"{:L}",1234)=="1234");
    std::ios_base::failure failure("read");runtime_unit::expect(failure.code()==std::io_errc::stream);
    return runtime_unit::finish();
}
