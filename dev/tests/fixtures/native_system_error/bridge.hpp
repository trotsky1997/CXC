// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <system_error>
const std::error_category* other_system()noexcept;
const std::error_category* other_generic()noexcept;
void throw_system(const std::error_code&,const std::string&);
