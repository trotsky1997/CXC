// SPDX-License-Identifier: Apache-2.0
#include <cx/native_stdexcept_abi.hpp>
#include <cstring>
// The error declaration consumer does not need even a stream forward.
void throw_with_string();
int main() {
    try { throw_with_string(); }
    catch(const std::runtime_error& value) {
        const std::runtime_error copy(value);
        return std::strcmp(copy.what(),"string-fwd-split")==0?42:2;
    }
    catch(...) {return 3;}
    return 1;
}
