// SPDX-License-Identifier: Apache-2.0
module;
#define CX_DETAIL_BUILD_MODULE 1
#include "json.hpp"
#undef CX_DETAIL_BUILD_MODULE

export module cx.json;
export namespace cx::json
{
	using impl::value;
	using impl::array;
	using impl::object;
	using impl::error;
	using impl::parse;
	using impl::stringify;
}
