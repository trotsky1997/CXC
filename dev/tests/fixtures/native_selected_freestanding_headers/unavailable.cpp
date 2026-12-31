// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
// Deliberately outside the explicit elementary Native header surface.
int main() {
    int values[2] = {2,1};
    std::sort(values,values + 2);
    return values[0];
}
