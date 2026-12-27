// SPDX-License-Identifier: Apache-2.0
template<class T> struct Owner {
    static int fail() {
        static_assert(sizeof(T)==0);
        return 42;
    }
};
int main(){return Owner<int>::fail();}
