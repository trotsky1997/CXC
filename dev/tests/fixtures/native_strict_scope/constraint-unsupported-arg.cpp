// SPDX-License-Identifier: Apache-2.0
template<class T> concept Nonempty=sizeof(T)>0;
template<Nonempty T> int select(T value) { return 7; }
int main() {
    int owner=7;
    return select<int*>(&owner);
}
