// SPDX-License-Identifier: Apache-2.0
extern "C" int switch_clean(int selector) {
    int value;
    switch(selector) {
    case 0: value=10; break;
    case 1: value=20; break;
    case 2: value=30; break;
    default: value=40; break;
    }
    return value;
}
extern "C" int switch_missing(int selector) {
    int value;
    switch(selector) {
    case 0: value=10; break;
    case 1: value=20; break;
    case 2: value=30; break;
    default: break;
    }
    return value; // missing-default
}
extern "C" int unknown_address(int* ptr) {
    int local=7;
    return *ptr+local;
}
extern "C" int switch_case_missing(int selector) {
    int value;
    switch(selector) {
    case 0: value=10; break;
    case 1: break;
    case 2: value=30; break;
    default: value=40; break;
    }
    return value; // missing-case
}
extern "C" int switch_shared(int selector) {
    int value;
    switch(selector) {
    case 0:
    case 1: value=7; break;
    case 2:
    default: value=9; break;
    }
    return value;
}
