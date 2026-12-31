// SPDX-License-Identifier: Apache-2.0
#include <cx/cv_composition_patterns.hpp>
static_assert(__is_same(cx::rt::remove_cv_t<const int*>,int*));
int main(){return 42;}
