// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cerrno>
#include <expected>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#define CX_DETAIL_LEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#define CX_DETAIL_NOMINMAX
#endif
#include <windows.h>
#ifdef CX_DETAIL_LEAN
#undef CX_DETAIL_LEAN
#undef WIN32_LEAN_AND_MEAN
#endif
#ifdef CX_DETAIL_NOMINMAX
#undef CX_DETAIL_NOMINMAX
#undef NOMINMAX
#endif
#else
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace cx::process::impl
{
struct result
{
	unsigned exit_code;
	int signal;
	bool success() const noexcept { return !signal && exit_code == 0; }
};

#ifdef _WIN32
inline std::expected<std::wstring, std::error_code> wide(const std::string& text)
{
	if (text.empty())
		return std::wstring{};
	if (text.size() > 32767)
		return std::unexpected(std::make_error_code(std::errc::argument_list_too_long));
	int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
	if (n <= 0)
		return std::unexpected(std::error_code(int(GetLastError()), std::system_category()));
	std::wstring s(std::size_t(n), L'\0');
	if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), s.data(), n))
		return std::unexpected(std::error_code(int(GetLastError()), std::system_category()));
	return s;
}

inline void quote(std::wstring& line, std::wstring_view arg)
{
	line += L'"';
	std::size_t slashes = 0;
	for (auto c : arg)
	{
		if (c == L'\\')
		{
			++slashes;
			continue;
		}
		line.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
		line += c;
		slashes = 0;
	}
	line.append(slashes * 2, L'\\');
	line += L'"';
}
#endif

// Run a specific file synchronously. No shell, glob expansion or implicit
// interpreter. Preserve the distinction between launch errors and child status.
inline std::expected<result, std::error_code> run(const std::string& file,
                                                   const std::vector<std::string>& args = {})
{
	const auto bad = std::make_error_code(std::errc::invalid_argument);
	if (file.empty() || file.find('\0') != std::string::npos)
		return std::unexpected(bad);
	for (auto& arg : args)
		if (arg.find('\0') != std::string::npos)
			return std::unexpected(bad);
#ifdef _WIN32
	if (file.find('"') != std::string::npos)
		return std::unexpected(bad);
	auto name = wide(file);
	if (!name)
		return std::unexpected(name.error());
	std::wstring line;
	quote(line, *name);
	for (auto& arg : args)
	{
		auto text = wide(arg);
		if (!text)
			return std::unexpected(text.error());
		line += L' ';
		quote(line, *text);
		if (line.size() >= 32767)
			return std::unexpected(std::make_error_code(std::errc::argument_list_too_long));
	}
	STARTUPINFOW info{};
	info.cb = sizeof(info);
	PROCESS_INFORMATION child{};
	if (!CreateProcessW(name->c_str(), line.data(), nullptr, nullptr, FALSE, 0,
	                    nullptr, nullptr, &info, &child))
		return std::unexpected(std::error_code(int(GetLastError()), std::system_category()));
	CloseHandle(child.hThread);
	DWORD status = 0;
	bool ok = WaitForSingleObject(child.hProcess, INFINITE) == WAIT_OBJECT_0 &&
	          GetExitCodeProcess(child.hProcess, &status);
	DWORD error = ok ? 0 : GetLastError();
	CloseHandle(child.hProcess);
	if (!ok)
		return std::unexpected(std::error_code(int(error), std::system_category()));
	return result{unsigned(status), 0};
#else
	std::vector<char*> argv;
	argv.reserve(args.size() + 2);
	argv.push_back(const_cast<char*>(file.c_str()));
	for (auto& arg : args)
		argv.push_back(const_cast<char*>(arg.c_str()));
	argv.push_back(nullptr);
	pid_t child;
	int rc = posix_spawn(&child, file.c_str(), nullptr, nullptr, argv.data(), environ);
	if (rc)
		return std::unexpected(std::error_code(rc, std::generic_category()));
	int status = 0;
	while (waitpid(child, &status, 0) < 0)
		if (errno != EINTR)
			return std::unexpected(std::error_code(errno, std::generic_category()));
	if (WIFEXITED(status))
		return result{unsigned(WEXITSTATUS(status)), 0};
	if (WIFSIGNALED(status))
		return result{0, WTERMSIG(status)};
	return std::unexpected(std::make_error_code(std::errc::no_child_process));
#endif
}
}

#ifndef CX_DETAIL_BUILD_MODULE
namespace cx::process
{
	using impl::result;
	using impl::run;
}
#endif
