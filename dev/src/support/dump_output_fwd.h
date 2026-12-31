// SPDX-License-Identifier: Apache-2.0
#pragma once
// Borrowed concrete counted output identity, not a standard stream facade.
#if __STDC_HOSTED__
#include <iosfwd>
namespace cxc::support { using DumpOutput=std::ostream; }
#else
namespace cx::native { class OutputStream; }
namespace cxc::support { using DumpOutput=cx::native::OutputStream; }
#endif
namespace cxc::support {
enum class DumpIndent : unsigned char { none, module_subtree };
}
