// SPDX-License-Identifier: Apache-2.0
extern "C" double sqrt(double) noexcept;
extern "C" float sqrtf(float) noexcept;
extern "C" double guarded_root(double x) {return sqrt(x);}
extern "C" float guarded_root32(float x) {return sqrtf(x);}
extern "C" double known_root(double x) {
    if(x>=0.0)return sqrt(x);
    return 77.0;
}
