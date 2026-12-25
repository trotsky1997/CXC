// SPDX-License-Identifier: Apache-2.0
template<class T> concept IntSized=sizeof(T)==sizeof(int);
template<class T> T select(T value) requires IntSized<T> { return value; }
int main() { return select(7)==7 ? 0 : 1; }
