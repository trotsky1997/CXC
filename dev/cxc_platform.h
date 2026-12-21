#pragma once

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace cxc {
typedef std::vector<std::string> Strings;

#ifdef _WIN32
// The driver's manifest selects the UTF-8 active code page on modern Windows.
// CreateProcessW also preserves argv when it includes spaces or trailing slashes.
inline std::wstring wide(const std::string& text)
{
	if (text.empty())
		return std::wstring();
	const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, nullptr, 0);
	if (size <= 0)
		return std::wstring();
	std::wstring value(static_cast<size_t>(size), L'\0');
	MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, &value[0], size);
	value.pop_back();
	return value;
}

inline std::string narrow(const wchar_t* text)
{
	const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
	if (size <= 0)
		return std::string();
	std::string value(static_cast<size_t>(size), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text, -1, &value[0], size, nullptr, nullptr);
	value.pop_back();
	return value;
}

// Windows searches the child's own executable directory for DLLs. Frontend
// executables live in libexec while the packaged dependencies are in bin.
// Update both the CRT and the inherited environment for this invocation.
inline bool install_driver_path(const std::string& engine)
{
	const auto end = engine.find_last_of("/\\");
	if (end == std::string::npos)
		return false;
	const auto bin = wide(engine.substr(0, end));
	if (bin.empty() || bin.find(L';') != std::wstring::npos)
		return false;
	const wchar_t* inherited = _wgetenv(L"PATH");
	const std::wstring path(inherited ? inherited : L"");
	if (path == bin || path.compare(0, bin.size() + 1, bin + L";") == 0)
		return true;
	const auto next = path.empty() ? bin : bin + L";" + path;
	return _wputenv_s(L"PATH", next.c_str()) == 0;
}
#endif

inline std::string program_path(const std::string& fallback)
{
#ifdef _WIN32
	std::vector<wchar_t> buffer(32768);
	DWORD n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
	if (n > 0 && n < buffer.size())
		return narrow(buffer.data());
#elif defined(__linux__)
	char buffer[8192];
	const ssize_t size = readlink("/proc/self/exe", buffer, sizeof(buffer));
	if (size > 0 && static_cast<size_t>(size) < sizeof(buffer))
		return std::string(buffer, static_cast<size_t>(size));
#endif
	return fallback;
}

inline bool executable(const std::string& path)
{
#ifdef _WIN32
	const DWORD attrs = GetFileAttributesW(wide(path).c_str());
	return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
#else
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode) && access(path.c_str(), X_OK) == 0;
#endif
}
} // namespace cxc
