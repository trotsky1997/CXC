// SPDX-License-Identifier: Apache-2.0
module;
#define CX_DETAIL_BUILD_MODULE 1
#include "testing.hpp"
#undef CX_DETAIL_BUILD_MODULE

export module cx.testing;
export namespace cx::testing
{
	using impl::suite;
}
