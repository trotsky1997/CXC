// SPDX-License-Identifier: Apache-2.0
#if defined(CX_IOSFWD_SOURCE_PROBE)
#include "../../../../sdk/runtime/include/cx/iosfwd_declarations.hpp"
#else
#include <iosfwd>
#endif
void inspect(std::istream& input){input.clear();} int main(){return 1;}
