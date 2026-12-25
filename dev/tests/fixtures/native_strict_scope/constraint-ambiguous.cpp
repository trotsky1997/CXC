// SPDX-License-Identifier: Apache-2.0
template<class T> concept First=sizeof(T)==sizeof(int);
template<class T> concept Second=sizeof(T)>0;
template<First T> int select(T value) { return 1; }
template<Second T> int select(T value) { return 2; }
int main() { return select(7); }
