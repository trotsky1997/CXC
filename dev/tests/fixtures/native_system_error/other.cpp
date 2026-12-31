// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
const std::error_category* other_system()noexcept{return &std::system_category();}
const std::error_category* other_generic()noexcept{return &std::generic_category();}
void throw_system(const std::error_code& code,const std::string& text){throw std::system_error(code,text);}
