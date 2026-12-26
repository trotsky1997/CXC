// SPDX-License-Identifier: Apache-2.0
#include <cx/native_assert.hpp>
int main() {
    cx::native::assertion_failure("x","task.cpp",42,"probe");
}
