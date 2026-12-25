// SPDX-License-Identifier: Apache-2.0
template<class T> T identity(T value) { return value; }
template<class T> T relay(T value) { return identity(value); }
int main() { return relay<int>(42)==42 ? 0 : 1; }
