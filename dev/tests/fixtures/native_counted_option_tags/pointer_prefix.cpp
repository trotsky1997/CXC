// SPDX-License-Identifier: Apache-2.0
#include "cxc_interpret_input_plan.h"
int main() {
    const char* unknown_extent="-x";
    return cxc::interpretation::input_plan_starts(std::string("-xc"),unknown_extent)?42:1;
}
