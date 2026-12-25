// SPDX-License-Identifier: Apache-2.0
int choose(bool condition) {
    int local;
    if (condition) local=11;
    else local=12;
    return local;
}
int main() {
    if (choose(true)!=11) return 1;
    if (choose(false)!=12) return 2;
    return 0;
}
