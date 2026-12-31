// SPDX-License-Identifier: Apache-2.0
namespace independent {
struct Wrong {
    unsigned long a;
    unsigned long b;
    unsigned long c;
    unsigned long* pointer;
};
template<class T> struct Inert { using type=T; };
template<class T> struct RuntimeStorage { T value; };
Inert<int> forbidden_storage;
}
int malformed_function() { return 2; }
