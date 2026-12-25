// SPDX-License-Identifier: Apache-2.0
template<class T> concept IntSized=sizeof(T)==sizeof(int);
template<class T> requires IntSized<T> T select(T value) { return value; }
template<> int select<int>(int value) { return 42; }
int main() { return select<int>(7)==42 ? 0 : 1; }
