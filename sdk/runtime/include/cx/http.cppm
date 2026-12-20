// SPDX-License-Identifier: Apache-2.0
module;
#define CX_DETAIL_BUILD_MODULE 1
#include "http.hpp"
#undef CX_DETAIL_BUILD_MODULE

export module cx.http;
export namespace cx::http
{
	using impl::response;
	using impl::parse_response;
	using impl::get;
}
