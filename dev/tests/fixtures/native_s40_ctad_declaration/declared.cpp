// SPDX-License-Identifier: Apache-2.0
template<class...> struct Item;
template<class T> struct Item<T> {
    T value;
};
template<class T> Item(T)->Item<T>;
int main(){return Item(42).value;}
