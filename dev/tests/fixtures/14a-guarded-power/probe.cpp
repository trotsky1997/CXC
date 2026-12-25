// SPDX-License-Identifier: Apache-2.0
extern "C" double pow(double,double) noexcept;
extern "C" float powf(float,float) noexcept;
extern "C" double guarded_square(double x) {return pow(x,2.0);}
extern "C" double guarded_reciprocal(double x) {return pow(x,-1.0);}
extern "C" float guarded_square32(float x) {return powf(x,2.0f);}
extern "C" float guarded_reciprocal32(float x) {return powf(x,-1.0f);}
