// SPDX-License-Identifier: Apache-2.0
struct Device { volatile int value; };
static_assert(__is_constructible(Device,int));
