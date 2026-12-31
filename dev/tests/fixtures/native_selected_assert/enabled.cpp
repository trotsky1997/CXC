// SPDX-License-Identifier: Apache-2.0
#include <cassert>
constexpr bool constant_success(){
    assert(2+2==4);
    return true;
}
static_assert(constant_success());
struct Condition {
    int* count;
    explicit operator bool() const noexcept {++*count;return true;}
};
#define NDEBUG
#include <cassert>
int disabled_after_enabled(){
    int count=0;
    assert(++count!=0);
    assert(undeclared_disabled_symbol,another_undeclared_disabled_symbol);
    return count;
}
#undef NDEBUG
#include <cassert>
int main(){
    int count=0;
    assert(++count==1);
    if(count!=1)return 1;
    assert((++count,count==2));
    if(count!=2)return 2;
    assert(Condition{&count});
    if(count!=3||disabled_after_enabled()!=0)return 3;
    assert(++count==4);
    if(count!=4)return 4;
    return 42;
}
