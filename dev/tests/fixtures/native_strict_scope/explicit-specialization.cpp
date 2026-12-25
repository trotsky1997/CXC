// SPDX-License-Identifier: Apache-2.0
template<class T> T choose(T value) { return value; }
template<> int choose<int>(int value) { return 42; }
int main() {
    if (choose<int>(7)!=42) return 1;
    if (choose(7)!=42) return 2;
    if (choose(8u)!=8u) return 3;
    return 0;
}
