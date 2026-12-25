// SPDX-License-Identifier: Apache-2.0
extern "C" double fabs(double) noexcept;
extern "C" float fabsf(float) noexcept;
extern "C" int abs(int) noexcept;
extern "C" long long llabs(long long) noexcept;
extern "C" double abs64_value(double x) {return fabs(x);}
extern "C" float abs32_value(float x) {return fabsf(x);}
extern "C" int abs32_integer(int x) {return abs(x);}
extern "C" long long abs64_integer(long long x) {return llabs(x);}
