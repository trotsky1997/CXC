// SPDX-License-Identifier: Apache-2.0
#include <memory>
namespace owner {
struct Throws {
    void operator()(int* p) const noexcept {delete p;}
};
void swap(Throws&,Throws&) noexcept(false);
}
int main(){
    std::unique_ptr<int,owner::Throws> a,b;
    a.swap(b);
}
