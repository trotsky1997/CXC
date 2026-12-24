// SPDX-License-Identifier: Apache-2.0
#include "callback.h"
typedef int (*transform)(int, void*);
struct operations { transform apply; };
static int add_bias(int value, void* context) { return value + *(int*)context; }
static const struct operations handlers[] = {{add_bias}};
static int dispatch(transform handler, int value, void* context) { return handler(value, context); }
int callback_pipeline(int value, int bias) { return dispatch(handlers[0].apply, value, &bias); }
