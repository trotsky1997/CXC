// SPDX-License-Identifier: Apache-2.0
template<class T> T inspect(T value) {
    const T owner=value;
    const T& view=owner;
    return view;
}
int main() { return inspect<int>(7)==7 ? 0 : 1; }
