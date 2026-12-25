// SPDX-License-Identifier: Apache-2.0
namespace api { int value=7; }
using api::value;
int main() {
    int value=0;
    return api::value;
}
