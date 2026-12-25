// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned marker(unsigned);
extern "C" int signed_table(int key) {
    switch(key) {
    case -4: return 10101;
    case -3: return -62007;
    case -1: return 54321;
    case 0: return -927;
    case 2: return 314159;
    case 3: return -70001;
    default: return -77;
    }
}
extern "C" unsigned high_table(unsigned key) {
    switch(key) {
    case 4294967289u: return 99123u;
    case 4294967290u: return 5u;
    case 4294967292u: return 0xffffffffu;
    case 4294967294u: return 1234567890u;
    case 4294967295u: return 63u;
    default: return 17u;
    }
}
extern "C" unsigned effect_switch(int key) {
    switch(key) {
    case -4: return marker(10u);
    case -3: return marker(20u);
    case -1: return marker(30u);
    case 0: return marker(40u);
    case 2: return marker(50u);
    case 3: return marker(60u);
    default: return marker(70u);
    }
}
