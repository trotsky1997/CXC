// SPDX-License-Identifier: Apache-2.0
extern "C" double strict_min(double a,double b) {return a<b?a:b;}
extern "C" double strict_max(double a,double b) {return a>b?a:b;}
extern "C" double inclusive_min(double a,double b) {return a<=b?a:b;}
extern "C" float strict_min32(float a,float b) {return a<b?a:b;}
