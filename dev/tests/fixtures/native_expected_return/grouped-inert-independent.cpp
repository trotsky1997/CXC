// SPDX-License-Identifier: Apache-2.0
// No expected role here. Actual fixed four-U64 declaration only;
// its real global object remains outside checked runtime scope.
namespace independent {
struct Four {
    unsigned long a;
    unsigned long b;
    unsigned long c;
    unsigned long d;
};
Four forbidden_storage;
}
int independent_function() { return 1; }
