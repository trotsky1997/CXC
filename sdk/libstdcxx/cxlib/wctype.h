#pragma once

#if __STDC_HOSTED__
#include_next <wctype.h>
#else
#include <cx/wctype.hpp>
#endif
