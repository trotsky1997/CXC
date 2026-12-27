// SPDX-License-Identifier: Apache-2.0
namespace model {struct Payload{int value;};}
namespace selected {
template<class T> struct Rejected {
    static_assert(sizeof(T)==0);
};
}
int main(){selected::Rejected<model::Payload> object;return 42;}
