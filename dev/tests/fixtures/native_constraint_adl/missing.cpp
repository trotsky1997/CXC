// SPDX-License-Identifier: Apache-2.0
template<class T> concept Invalid = requires { missing_hook(42); };
template<class T> struct Match {};
template<Invalid T> struct Match<T> {};
int main(){return 42;}
