// SPDX-License-Identifier: Apache-2.0
#include <expected>
// No-exception consumers retain only unchecked access.
void checked(std::expected<int,int>& result) { result.value(); }
