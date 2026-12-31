// SPDX-License-Identifier: Apache-2.0
#include <pthread.h>
// The static startup does not own any pthread lifecycle operation.
int main() { return static_cast<int>(pthread_self()); }
