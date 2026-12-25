// SPDX-License-Identifier: Apache-2.0
template<class T> concept IntSized=sizeof(T)==sizeof(int);
template<class T> requires IntSized<T> T select(T value) { return value; }
int main() { return select<int>(7)==7 ? 0 : 1; }
