#pragma once

#if defined(__linux__) && defined(__x86_64__)
#include "../sdk/runtime/native_descriptor_linux.hpp"
#else
#include <cerrno>
#endif
#if __STDC_HOSTED__
#include <cstdio>
#else
#include <cx/stdio.hpp>
#endif
#include <cstdlib>
#include <cstring>
#if __STDC_HOSTED__
#include <iostream>
#else
#include <cx/native_output_api.hpp>
#endif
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
#include <io.h>
#elif __STDC_HOSTED__
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#elif defined(__linux__) && defined(__x86_64__)
#include <cx/native_platform_linux.hpp>
#else
#error "Native driver platform requires the explicit Linux x64 scope"
#endif

namespace cxc {
typedef std::vector<std::string> Strings;

// Existing hosted maintenance retains its standard stream semantics. The
// selected Native path uses the actual explicit byte-range output API; the
// real string owner remains a separate required library dependency.
inline void driver_error(const std::string& message)
{
#if __STDC_HOSTED__
	std::cerr << "cxc: " << message << '\n';
#else
	auto& sink=cx::native::standard_error();
	(void)(cx::native::output_write(sink,"cxc: ",5) &&
		cx::native::output_write(sink,message.data(),message.size()) &&
		cx::native::output_write(sink,"\n",1));
#endif
}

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
#if __STDC_HOSTED__
	const ssize_t size = readlink("/proc/self/exe", buffer, sizeof(buffer));
#else
	const long size = cx::native::read_executable_path(buffer, sizeof(buffer));
#endif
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
#elif __STDC_HOSTED__
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode) && access(path.c_str(), X_OK) == 0;
#else
	return cx::native::is_executable(path.c_str(), path.size()+1) == 1;
#endif
}

// Separate temporary files prevent a long preprocessor output from
// blocking diagnostic output on the other stream.
struct Capture
{
	std::string directory;
	FILE* out;
	FILE* err;
	Capture() : out(nullptr), err(nullptr) {}
	Capture(const Capture&) = delete;
	Capture& operator=(const Capture&) = delete;

	static FILE* file(const std::string& path, bool create)
	{
#ifdef _WIN32
		return _wfopen(wide(path).c_str(), create ? L"w+bN" : L"rbN");
#else
		if (!create)
			return std::fopen(path.c_str(), "rb");
#if __STDC_HOSTED__
		int fd = open(path.c_str(), O_CREAT | O_EXCL | O_RDWR | O_CLOEXEC, 0600);
		if (fd < 0)
			return nullptr;
		if (fd < 3)
		{
			int copy = fcntl(fd, F_DUPFD_CLOEXEC, 3);
			close(fd);
			if (copy < 0)
				return nullptr;
			fd = copy;
		}
#else
		int fd = cx::native::open_capture(path.c_str(), path.size()+1);
		if (fd < 0)
			return nullptr;
#endif
		FILE* stream = fdopen(fd, "w+b");
		if (!stream)
#if __STDC_HOSTED__
			close(fd);
#else
			(void)cx::native::close_capture(fd);
#endif
		return stream;
#endif
	}

	bool prepare()
	{
#ifdef _WIN32
		std::vector<wchar_t> buffer(32768);
		DWORD n = GetTempPathW(static_cast<DWORD>(buffer.size()), buffer.data());
		if (!n || n >= buffer.size())
			return false;
		std::string prefix = narrow(buffer.data()) + "cxc-json-" + std::to_string(GetCurrentProcessId()) + "-";
		for (unsigned i = 0; i < 128; ++i)
		{
			const std::string candidate = prefix + std::to_string(i);
			if (CreateDirectoryW(wide(candidate).c_str(), nullptr))
			{
				directory = candidate;
				break;
			}
			if (GetLastError() != ERROR_ALREADY_EXISTS)
				return false;
		}
		if (directory.empty())
			return false;
#else
#if __STDC_HOSTED__
		std::string path = std::string(P_tmpdir) + "/cxc-json-XXXXXX";
#else
		// Native Linux capture uses the same fixed temporary root; the
		// actual mkdtemp provider exclusively creates its 0700 directory.
		std::string path("/tmp/cxc-json-XXXXXX");
#endif
		if (!mkdtemp(&path[0]))
			return false;
		directory = path;
#endif
		out = file(directory + "/out", true);
		err = file(directory + "/err", true);
		return out && err;
	}

	std::string facts_path() const { return directory + "/facts.jsonl"; }

	~Capture() { cleanup(); }

	void cleanup()
	{
		if (out)
			std::fclose(out);
		if (err)
			std::fclose(err);
		out = err = nullptr;
		if (directory.empty())
			return;
#ifdef _WIN32
		DeleteFileW(wide(directory + "/out").c_str());
		DeleteFileW(wide(directory + "/err").c_str());
		DeleteFileW(wide(facts_path()).c_str());
		RemoveDirectoryW(wide(directory).c_str());
#elif __STDC_HOSTED__
		unlink((directory + "/out").c_str());
		unlink((directory + "/err").c_str());
		unlink(facts_path().c_str());
		rmdir(directory.c_str());
#else
		const std::string output=directory+"/out", error=directory+"/err", facts=facts_path();
		(void)cx::native::remove_capture_file(output.c_str(),output.size()+1);
		(void)cx::native::remove_capture_file(error.c_str(),error.size()+1);
		(void)cx::native::remove_capture_file(facts.c_str(),facts.size()+1);
		(void)cx::native::remove_capture_directory(directory.c_str(),directory.size()+1);
#endif
		directory.clear();
	}
};

#ifdef _WIN32
inline bool absolute_program(const std::string& path)
{
	return path.compare(0, 2, "\\\\") == 0 ||
		(path.size() > 2 && path[1] == ':' && (path[2] == '\\' || path[2] == '/'));
}

// Invert the Microsoft CRT argv parser. The executable is supplied
// separately to CreateProcessW. No shell expands any of these characters.
inline std::wstring child_arguments(const Strings& args)
{
	std::wstring result;
	for (const auto& arg : args)
	{
		if (!result.empty())
			result += L' ';
		result += L'"';
		size_t slashes = 0;
		for (wchar_t c : wide(arg))
		{
			if (c == L'\\')
			{
				++slashes;
				continue;
			}
			result.append(c == L'"' ? 2 * slashes + 1 : slashes, L'\\');
			result += c;
			slashes = 0;
		}
		result.append(2 * slashes, L'\\');
		result += L'"';
	}
	return result;
}

struct ChildHandles
{
	HANDLE streams[3];
	ChildHandles() : streams{} {}
	~ChildHandles()
	{
		for (HANDLE h : streams)
			if (h && h != INVALID_HANDLE_VALUE)
				CloseHandle(h);
	}

	bool inherit(Capture& capture)
	{
		HANDLE parent = GetCurrentProcess();
		HANDLE sources[] = { GetStdHandle(STD_INPUT_HANDLE), (HANDLE)_get_osfhandle(_fileno(capture.out)),
			(HANDLE)_get_osfhandle(_fileno(capture.err)) };
		for (int i = 0; i < 3; ++i)
		{
			if (sources[i] && sources[i] != INVALID_HANDLE_VALUE &&
				DuplicateHandle(parent, sources[i], parent, &streams[i], 0, TRUE, DUPLICATE_SAME_ACCESS))
				continue;
			if (i != 0)
				return false;
			SECURITY_ATTRIBUTES attributes = { sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
			streams[0] = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes,
				OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (streams[0] == INVALID_HANDLE_VALUE)
				return false;
		}
		return true;
	}
};

inline bool run_child(const Strings& args, Capture& capture, unsigned long& exit_code)
{
	ChildHandles handles;
	if (!handles.inherit(capture))
		return false;
	STARTUPINFOEXW start = {};
	start.StartupInfo.cb = sizeof(start);
	start.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
	start.StartupInfo.hStdInput = handles.streams[0];
	start.StartupInfo.hStdOutput = handles.streams[1];
	start.StartupInfo.hStdError = handles.streams[2];
	SIZE_T size = 0;
	InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
	std::vector<unsigned char> data(size);
	start.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(data.data());
	if (!InitializeProcThreadAttributeList(start.lpAttributeList, 1, 0, &size))
		return false;
	PROCESS_INFORMATION child = {};
	std::wstring line = child_arguments(args);
	bool created = UpdateProcThreadAttribute(start.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
					   handles.streams, sizeof(handles.streams), nullptr, nullptr) &&
		CreateProcessW(wide(args.front()).c_str(), &line[0], nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT,
			nullptr, nullptr, &start.StartupInfo, &child);
	DeleteProcThreadAttributeList(start.lpAttributeList);
	if (!created)
		return false;
	CloseHandle(child.hThread);
	bool ok = WaitForSingleObject(child.hProcess, INFINITE) == WAIT_OBJECT_0 &&
		GetExitCodeProcess(child.hProcess, &exit_code);
	CloseHandle(child.hProcess);
	return ok;
}
#else
// Keep the linked compiler in this process. The saved descriptors must not
// be inherited by compiler tools as extra writers on the JSON output pipe.
struct Redirect
{
	int original[2];
	Redirect() : original{ -1, -1 } {}
	Redirect(const Redirect&) = delete;
	Redirect& operator=(const Redirect&) = delete;

	static bool replace(int from, int to)
	{
#if defined(__linux__) && defined(__x86_64__)
		// Preserve the actual redirect retry contract; each raw primitive
		// invocation has bounded work and exposes interruptions precisely.
		int result;
		do { result = cxc_native_descriptor::replace(from, to); }
		while (result == cxc_native_descriptor::interrupted());
		return result >= 0;
#else
		while (dup2(from, to) < 0)
			if (errno != EINTR)
				return false;
		return true;
#endif
	}

	static bool flush()
	{
#if __STDC_HOSTED__
		std::cout.flush();
		std::cerr.flush();
		std::fflush(nullptr);
		return true; // Preserve existing maintenance behavior.
#else
		return cx::native::flush_standard_output();
#endif
	}

	bool restore()
	{
		// Restore owned descriptors even if a Native output flush reports
		// failure; the restoration result then remains unsuccessful.
		bool ok = flush();
		for (int i = 0; i != 2; ++i)
			if (original[i] != -1)
			{
				if (!replace(original[i], i + 1))
					ok = false;
#if defined(__linux__) && defined(__x86_64__)
				(void)cxc_native_descriptor::close_owned(original[i]);
#else
				close(original[i]);
				original[i] = -1;
#endif
			}
		return ok;
	}

	bool start(const Capture& files)
	{
		// POSIX standard descriptor numbers are exactly these two values;
		// the explicit Native provider does not supply a fake unistd.h.
		constexpr int output_fd=1,error_fd=2;
		if (!flush())
			return false;
#if defined(__linux__) && defined(__x86_64__)
		// The stored sentinel stays -1 for all failures; raw errors remain
		// available at the common primitive boundary.
		const int out_backup = cxc_native_descriptor::duplicate_cloexec(output_fd);
		const int err_backup = cxc_native_descriptor::duplicate_cloexec(error_fd);
		original[0] = out_backup < 0 ? -1 : out_backup;
		original[1] = err_backup < 0 ? -1 : err_backup;
#else
		original[0] = fcntl(output_fd, F_DUPFD_CLOEXEC, 3);
		original[1] = fcntl(error_fd, F_DUPFD_CLOEXEC, 3);
#endif
		return original[0] >= 0 && original[1] >= 0 && replace(fileno(files.out), output_fd) &&
			replace(fileno(files.err), error_fd);
	}

	~Redirect()
	{
		if (original[0] != -1 || original[1] != -1)
			restore();
	}
};
#endif
} // namespace cxc
