// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <system_error>
#include <type_traits>
#include "runtime_ieee_test.hpp"
static_assert(std::is_error_code_enum_v<std::io_errc>);
static_assert(std::is_base_of_v<std::system_error,std::ios_base::failure>);
static_assert(std::is_nothrow_copy_constructible_v<std::ios_base::failure>);
int main(){
    auto code=std::make_error_code(std::io_errc::stream);
    runtime_unit::expect(code&&code.category()==std::iostream_category()&&code==std::io_errc::stream);
    runtime_unit::expect(code.default_error_condition()==std::make_error_condition(std::io_errc::stream));
    std::ios_base::failure failure("read");auto copied=failure;
    runtime_unit::expect(copied.code()==code&&std::string_view(copied.what())=="read: iostream error");
    auto custom=std::make_error_code(std::errc::permission_denied);
    std::ios_base::failure operation("open",custom);runtime_unit::expect(operation.code()==custom);
    std::ostringstream output;output.setstate(std::ios::failbit);
    runtime_unit::expect(output.fail()&&output.exceptions()==std::ios::goodbit);
#if defined(__cpp_exceptions)
    bool caught=false;try{output.exceptions(std::ios::failbit);}catch(const std::ios_base::failure& error){caught=error.code()==code&&output.fail();}
    runtime_unit::expect(caught);output.exceptions(std::ios::goodbit);
#endif
    output.clear();output<<42;runtime_unit::expect(output.str()=="42"&&!output.fail());
    return runtime_unit::finish();
}
