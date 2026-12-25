// SPDX-License-Identifier: Apache-2.0
#pragma once
struct Mixed { double real; long integer; };
struct Wide { long first; double middle; long last; };
static_assert(sizeof(Mixed) == 16 && alignof(Mixed) == 8);
static_assert(sizeof(Wide) == 24 && alignof(Wide) == 8);
extern "C" {
Mixed host_mixed(Mixed value, long delta);
Mixed cxc_mixed(Mixed value, long delta);
Wide host_wide(Wide value, long delta);
Wide cxc_wide(Wide value, long delta);
double host_spill(long, long, long, long, long, long, Mixed, double);
double cxc_spill(long, long, long, long, long, long, Mixed, double);
int cxc_check(long seed);
}
