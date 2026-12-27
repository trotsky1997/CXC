// SPDX-License-Identifier: Apache-2.0
template<class U> int fail(const U&) {
    static_assert(sizeof(U)==0);
    return 42;
}
int main(){return fail(1);}
