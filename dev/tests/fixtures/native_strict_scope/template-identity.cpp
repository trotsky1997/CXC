// SPDX-License-Identifier: Apache-2.0
template<class T> T identity(T value) { return value; }
int main() { return identity<int>(42)==42 ? 0 : 1; }
