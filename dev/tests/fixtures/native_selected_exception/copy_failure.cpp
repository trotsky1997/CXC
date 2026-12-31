// SPDX-License-Identifier: Apache-2.0
#include <exception>
struct Error {
    Error()=default;
    Error(const Error&){throw 42;}
};
int main() {
    auto p=std::make_exception_ptr(Error{});
    if(!p)return 1;
    try{std::rethrow_exception(p);}
    catch(int i){return i;}
    catch(...){return 2;}
    return 3;
}
