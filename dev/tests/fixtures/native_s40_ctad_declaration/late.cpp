// SPDX-License-Identifier: Apache-2.0
template<class T>struct Later;
template<class T>struct Later<T*>{T* value;};
template<class T> Later(T*)->Later<T*>;
int before(int* x) {return *Later(x).value;}
template<class T>struct Later{T value; Later(T x):value(x){}};
int main(){int x=17; return before(&x)+Later(25).value;}
