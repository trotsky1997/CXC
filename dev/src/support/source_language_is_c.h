// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lex/source_language.h"
namespace cxc::support {
static inline bool source_is_c(SourceLanguage language) noexcept {
    return language==SourceLanguage::C;
}
}
