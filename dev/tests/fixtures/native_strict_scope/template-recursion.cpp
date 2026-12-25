// SPDX-License-Identifier: Apache-2.0
template<class T> T recurse(T value) {
    return recurse<T>(value);
}
int main() { return recurse<int>(7); }
