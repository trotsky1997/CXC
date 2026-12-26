// SPDX-License-Identifier: Apache-2.0
#include <cx/native_output_api.hpp>
int main() { return cx::native::output_good(cx::native::standard_output())?42:1; }
