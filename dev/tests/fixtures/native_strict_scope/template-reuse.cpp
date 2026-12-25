// SPDX-License-Identifier: Apache-2.0
template<class T> T identity(T value) { return value; }
int main() {
    if (identity<int>(7)!=7) return 1;
    if (identity(8)!=8) return 2;
    if (identity<int>(9)!=9) return 3;
    return 0;
}
