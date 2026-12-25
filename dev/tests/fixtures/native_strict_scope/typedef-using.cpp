// SPDX-License-Identifier: Apache-2.0
namespace domain {
    typedef int Number;
    Number answer() { return 42; }
}
using domain::Number;
using domain::answer;
int main() {
    typedef Number Local;
    Local value=answer();
    return value==42 ? 0 : 1;
}
