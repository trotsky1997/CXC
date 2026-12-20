// SPDX-License-Identifier: Apache-2.0
module;
#define CX_DETAIL_BUILD_MODULE 1
#include "process.hpp"
#undef CX_DETAIL_BUILD_MODULE

export module cx.process;
export namespace cx::process
{
	using impl::result;
	using impl::run;
}
