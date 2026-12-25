// SPDX-License-Identifier: Apache-2.0
template<class T> concept IntSized=sizeof(T)==sizeof(int);
template<IntSized T> T select(T value) { return value; }
int main() {
    if (select(7)!=7) return 1;
    if (select<int>(8)!=8) return 2;
    return 0;
}
