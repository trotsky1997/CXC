#pragma once

#include "support/dump_output_fwd.h"

namespace syntax {

struct TranslationUnit;

// Writes the PA5 dump of one translation unit's tree, rooted at
// `translation-unit`: one node per line, indented two spaces per level,
// with the checked-in fixtures' labels and leaf-token formats. Output is
// buffered in bounded chunks (deep nesting makes the indentation alone
// quadratic). The dump is a view; nothing reads it back.
bool PrintTranslationUnit(const TranslationUnit& unit, cxc::support::DumpOutput& out,
                          cxc::support::DumpIndent indent=cxc::support::DumpIndent::none);

} // namespace syntax
