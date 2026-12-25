// SPDX-License-Identifier: Apache-2.0
template<class T> T identity(T value) { return value; }
int main() {
    if (identity<int>(7)!=7) return 1;
    if (identity(8u)!=8u) return 2;
    return 0;
}
