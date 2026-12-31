// SPDX-License-Identifier: Apache-2.0
// Actual selected FILE type/API declarations, no runtime stream demand.
#include <cx/stdio.hpp>
struct Independent;
typedef struct Other OpaqueOther;
namespace owned {
    struct Hidden;
    using Alias = Hidden;
}
int main() { return 42; }
