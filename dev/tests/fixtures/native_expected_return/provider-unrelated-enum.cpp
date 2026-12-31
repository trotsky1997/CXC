// SPDX-License-Identifier: Apache-2.0
#include "provider.cpp"
// No source-plan role for this distinct real enum, even though its
// standalone typed shape matches the selected enum.
namespace unrelated { enum class Other : std::uint8_t { one, two }; }
