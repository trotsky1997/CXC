// SPDX-License-Identifier: Apache-2.0
#include <cassert>
#include <cx/native_output.hpp>
bool check_once(){
    cx::native::standard_output().text("assert-check-once\n").flush();
    return false;
}
int fail_case(){
    assert(check_once());
    cx::native::standard_output().text("invalid-continuation\n").flush();
    return 99;
}
int main(){return fail_case();}
