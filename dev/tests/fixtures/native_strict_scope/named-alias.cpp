// SPDX-License-Identifier: Apache-2.0
namespace api {
    using Number=int;
    Number answer() { Number value=7; return value; }
}
namespace stable=api;
using Number=stable::Number;
int main() {
    Number result=stable::answer();
    { using Number=int; Number result=8; if(result!=8)return 1; }
    return result==7 ? 0 : 2;
}
