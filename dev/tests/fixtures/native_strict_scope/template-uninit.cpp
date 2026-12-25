// SPDX-License-Identifier: Apache-2.0
template<class T> T invalid() {
    T local;
    return local;
}
int main() { return invalid<int>(); }
