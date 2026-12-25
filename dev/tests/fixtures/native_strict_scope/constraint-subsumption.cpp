// SPDX-License-Identifier: Apache-2.0
template<class T> concept IntSized=sizeof(T)==sizeof(int);
template<class T> concept Refined=IntSized<T> && (sizeof(T)>0);
template<class T> requires IntSized<T> int select(T value) { return 11; }
template<class T> requires Refined<T> int select(T value) { return 42; }
int main() { return select(7)==42 ? 0 : 1; }
