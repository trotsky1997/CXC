// SPDX-License-Identifier: Apache-2.0
template<class T> const T& leak() {
    T local=7;
    return local;
}
int main() { return leak<int>(); }
