// SPDX-License-Identifier: Apache-2.0
#if defined(CX_IOSFWD_SOURCE_PROBE)
#include "../../../../sdk/runtime/include/cx/iosfwd_declarations.hpp"
#else
#include <iosfwd>
#endif
int observe(std::ostream* stream) noexcept {return stream==nullptr?0:1;} int main(){return observe(nullptr);}
