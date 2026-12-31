// SPDX-License-Identifier: Apache-2.0
#include "driver/host_link.h"
#include "support/tool_errors.h"
#if __STDC_HOSTED__
#include <cstdio>
#include <unistd.h>
#endif

int main()
{
	using namespace driver;
	const std::vector<std::string> args = { "--internal-link", "-pie", "-no-pie", "-shared", "-Xlinker",
		"--gc-sections", "-static", "-Wl,-z,now", "-fuse-ld=lld", "-Wl", "-Xlinker" };
	HostLinkOptions opts;
	for (size_t i = 0; i < 9; ++i)
		if (!parse_host_link_option(args, i, i, &opts))
			return 1;
	if (!opts.internal || !opts.shared || opts.pie != -1 || opts.arguments.size() != 8)
		return 2;
	for (size_t i = 1; i < 9; ++i)
		if (opts.arguments[i - 1].value != args[i] || opts.arguments[i - 1].before_input != (i == 5 ? 4 : i))
			return 3;
	size_t cursor = 4;
	if (!parse_host_link_option(args, cursor, 0) || cursor != 5)
		return 4;
	cursor = 9;
	if (parse_host_link_option(args, cursor, 0, &opts) || cursor != 9 || opts.arguments.size() != 8)
		return 5;
	cursor = 10;
	try
	{
		parse_host_link_option(args, cursor, 0, &opts);
		return 6;
	}
	catch (const InvocationError&)
	{
		if (cursor != 10 || opts.arguments.size() != 8)
			return 7;
	}

	if (host_link_available(native::Target::Wasm32))
		return 8;
#if __STDC_HOSTED__
	if (!host_link_available(native::host_target()) || run_host_linker({ "/bin/sh", "-c", "exit 23" }) != 23)
		return 9;
	std::string path;
	{
		HostLinkObjects temporary;
		path = temporary.add();
		auto* file = std::fopen(path.c_str(), "wb");
		if (!file || std::fclose(file) != 0 || path == temporary.add())
			return 10;
	}
	if (access(path.c_str(), F_OK) == 0 || access(path.substr(0, path.rfind('/')).c_str(), F_OK) == 0)
		return 11;
#else
	if (host_link_available(native::host_target()))
		return 12;
	try
	{
		run_host_linker({ "/bin/false" });
		return 13;
	}
	catch (const InvocationError&)
	{}
	try
	{
		HostLinkObjects temporary;
		temporary.add();
		return 14;
	}
	catch (const InvocationError&)
	{}
#endif
	return 42;
}
