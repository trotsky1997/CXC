// SPDX-License-Identifier: Apache-2.0
#pragma once

// Freestanding C rand/srand compatibility declarations. This interface is not
// a source of cryptographic randomness.
#ifndef RAND_MAX
#define RAND_MAX 2147483647
#endif

#ifdef __cplusplus
extern "C" {
#endif

int rand(void);
void srand(unsigned int seed);

#ifdef __cplusplus
}
#endif
