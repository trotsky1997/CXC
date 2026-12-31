// SPDX-License-Identifier: Apache-2.0
namespace selected {
template<class T> struct Rejected {
    static_assert(sizeof(T)==0);
};
}
int main(){selected::Rejected<int[2]> object;return 42;}
