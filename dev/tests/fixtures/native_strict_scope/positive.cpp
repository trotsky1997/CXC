// SPDX-License-Identifier: Apache-2.0
namespace api { int answer(){ if (true) { const int value=7; return value; } else { return 8; } } }
namespace stable=api;
int main() {
    int local;
    local=stable::answer();
    if (using Value=int; local==7) {
        Value inner=local;
        return inner==7 ? 0 : 1;
    }
    return 2;
}
