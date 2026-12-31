// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <any>

struct Payload {
    int value;
};
std::any transferred();
std::any hidden();
int value_in_provider(const std::any&);
void wrong_type(const std::any&);
