// SPDX-License-Identifier: Apache-2.0
module;
#define CX_DETAIL_BUILD_MODULE 1
#include "net.hpp"
#undef CX_DETAIL_BUILD_MODULE

export module cx.net;
export namespace cx::net
{
	using impl::tcp_stream;
	using impl::tcp_listener;
}
