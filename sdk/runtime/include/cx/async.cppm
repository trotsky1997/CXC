// SPDX-License-Identifier: Apache-2.0
module;
#define CX_DETAIL_BUILD_MODULE 1
#include "async.hpp"
#undef CX_DETAIL_BUILD_MODULE

export module cx.async;
export namespace cx::async
{
	using impl::pool;
}
