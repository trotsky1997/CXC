// SPDX-License-Identifier: Apache-2.0
#include <expected>
struct alignas(32) Wide {~Wide(){}};
std::expected<void,Wide> value;
