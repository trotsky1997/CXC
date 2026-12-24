// SPDX-License-Identifier: Apache-2.0
#include <system_error>
#include <cx/errno.hpp>
#include "runtime_ieee_test.hpp"
namespace {
class application_category final:public std::error_category {
public:
    const char* name()const noexcept override{return "application";}
    std::string message(int value)const override{return value==7?"not ready":"other";}
};
}
int main(){
    std::error_code empty;
    runtime_unit::expect(!empty&&empty.value()==0&&empty.category()==std::system_category());
    std::error_code missing(CX_ENOENT,std::system_category());
    runtime_unit::expect(missing==std::errc::no_such_file_or_directory);
    runtime_unit::expect(missing.default_error_condition()==std::make_error_condition(std::errc::no_such_file_or_directory));
    runtime_unit::expect(missing.message().size()!=0);
    std::error_code unsupported(CX_ENOSYS,std::system_category());
    runtime_unit::expect(unsupported==std::errc::function_not_supported);
    std::error_code encoding(CX_EILSEQ,std::system_category());
    runtime_unit::expect(encoding==std::errc::illegal_byte_sequence);
    std::error_condition generic=std::errc::permission_denied;
    runtime_unit::expect(generic==std::error_code(CX_EACCES,std::system_category()));
    generic.clear();runtime_unit::expect(!generic&&generic.category()==std::generic_category());
    application_category application;
    std::error_code custom(7,application);
    runtime_unit::expect(custom.message()=="not ready"&&custom.default_error_condition()==std::error_condition(7,application));
    runtime_unit::expect(custom!=std::make_error_code(std::errc::argument_list_too_long));
    std::system_error error(custom,"operation");
    runtime_unit::expect(error.code()==custom&&std::string_view(error.what())=="operation: not ready");
    missing.clear();runtime_unit::expect(!missing&&missing.category()==std::system_category());
    return runtime_unit::finish();
}
