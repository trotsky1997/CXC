// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cerrno>
#include <cstdint>
#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

namespace cx::net::impl
{
#ifdef _WIN32
using socket_type = SOCKET;
using socklen = int;
inline constexpr auto invalid = INVALID_SOCKET;
inline void close_socket(socket_type s) noexcept { closesocket(s); }
inline std::error_code last_error() { return {WSAGetLastError(), std::system_category()}; }

inline std::error_code startup()
{
	struct context
	{
		WSADATA data{};
		int status = WSAStartup(MAKEWORD(2, 2), &data);
		~context() { if (!status) WSACleanup(); }
	};
	static context instance;
	return {instance.status, std::system_category()};
}

inline socket_type open_socket(int family)
{
	return WSASocketW(family, SOCK_STREAM, IPPROTO_TCP, nullptr, 0,
	                  WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
}
#else
using socket_type = int;
using socklen = socklen_t;
inline constexpr int invalid = -1;
inline void close_socket(socket_type s) noexcept { ::close(s); }
inline std::error_code last_error() { return {errno, std::generic_category()}; }
inline std::error_code startup() { return {}; }
inline socket_type open_socket(int family)
{
	return ::socket(family, SOCK_STREAM | SOCK_CLOEXEC, IPPROTO_TCP);
}
#endif

class resource
{
protected:
	socket_type fd_ = invalid;
	explicit resource(socket_type fd) noexcept : fd_(fd) {}
	~resource() { if (fd_ != invalid) close_socket(fd_); }
	resource(const resource&) = delete;
	resource& operator=(const resource&) = delete;
	resource(resource&& other) noexcept : fd_(std::exchange(other.fd_, invalid)) {}
	resource& operator=(resource&& other) noexcept
	{
		if (this != &other)
		{
			if (fd_ != invalid)
				close_socket(fd_);
			fd_ = std::exchange(other.fd_, invalid);
		}
		return *this;
	}
};

class tcp_listener;
class tcp_stream : private resource
{
	friend class tcp_listener;
	explicit tcp_stream(socket_type fd) noexcept : resource(fd) {}

public:
	static std::expected<tcp_stream, std::error_code> connect(const std::string& host, std::uint16_t port)
	{
		if (host.empty() || host.find('\0') != std::string::npos || !port)
			return std::unexpected(std::make_error_code(std::errc::invalid_argument));
		if (auto ec = startup())
			return std::unexpected(ec);
		addrinfo hints{};
		hints.ai_socktype = SOCK_STREAM;
		hints.ai_protocol = IPPROTO_TCP;
		hints.ai_flags = AI_NUMERICSERV;
		addrinfo* first = nullptr;
		if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &first))
			return std::unexpected(std::make_error_code(std::errc::host_unreachable));
		std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> guard(first, freeaddrinfo);
		auto ec = std::make_error_code(std::errc::address_not_available);
		for (auto* address = first; address; address = address->ai_next)
		{
			tcp_stream s(open_socket(address->ai_family));
			if (s.fd_ != invalid &&
			    ::connect(s.fd_, address->ai_addr, socklen(address->ai_addrlen)) == 0)
				return s;
			ec = last_error();
		}
		return std::unexpected(ec);
	}

	std::expected<void, std::error_code> io_timeout(unsigned millis)
	{
#ifdef _WIN32
		DWORD limit = millis;
#else
		timeval limit{long(millis / 1000), long(millis % 1000) * 1000};
#endif
		for (int opt : {SO_RCVTIMEO, SO_SNDTIMEO})
			if (setsockopt(fd_, SOL_SOCKET, opt, reinterpret_cast<const char*>(&limit), sizeof(limit)))
				return std::unexpected(last_error());
		return {};
	}

	std::expected<void, std::error_code> send_all(std::string_view data)
	{
		while (!data.empty())
		{
			const int chunk = data.size() < 1048576 ? int(data.size()) : 1048576;
#ifdef _WIN32
			auto written = ::send(fd_, data.data(), chunk, 0);
#else
			auto written = ::send(fd_, data.data(), std::size_t(chunk), MSG_NOSIGNAL);
			if (written < 0 && errno == EINTR)
				continue;
#endif
			if (written < 0)
				return std::unexpected(last_error());
			if (!written)
				return std::unexpected(std::make_error_code(std::errc::broken_pipe));
			data.remove_prefix(std::size_t(written));
		}
		return {};
	}

	// An empty successful read of a nonempty buffer means EOF.
	std::expected<std::size_t, std::error_code> read_some(char* data, std::size_t n)
	{
		if (!data || !n)
			return std::unexpected(std::make_error_code(std::errc::invalid_argument));
		for (;;)
		{
#ifdef _WIN32
			auto used = ::recv(fd_, data, n < 1048576 ? int(n) : 1048576, 0);
#else
			auto used = ::recv(fd_, data, n < 1048576 ? n : 1048576, 0);
			if (used < 0 && errno == EINTR)
				continue;
#endif
			if (used < 0)
				return std::unexpected(last_error());
			return std::size_t(used);
		}
	}
};

class tcp_listener : private resource
{
	explicit tcp_listener(socket_type fd) noexcept : resource(fd) {}
	std::uint16_t port_{};

public:
	// Explicitly loopback-only, with an OS-selected port by default.
	static std::expected<tcp_listener, std::error_code> loopback(std::uint16_t port = 0)
	{
		if (auto ec = startup())
			return std::unexpected(ec);
		tcp_listener server(open_socket(AF_INET));
		if (server.fd_ == invalid)
			return std::unexpected(last_error());
		sockaddr_in local{};
		local.sin_family = AF_INET;
		local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		local.sin_port = htons(port);
		auto addr = reinterpret_cast<sockaddr*>(&local);
		socklen size = sizeof(local);
		if (::bind(server.fd_, addr, size) || ::listen(server.fd_, 16) ||
		    ::getsockname(server.fd_, addr, &size))
			return std::unexpected(last_error());
		server.port_ = ntohs(local.sin_port);
		return server;
	}
	std::uint16_t port() const noexcept { return port_; }

	std::expected<tcp_stream, std::error_code> accept()
	{
		for (;;)
		{
#ifdef _WIN32
			auto client = ::accept(fd_, nullptr, nullptr);
#else
			auto client = ::accept4(fd_, nullptr, nullptr, SOCK_CLOEXEC);
			if (client == invalid && errno == EINTR)
				continue;
#endif
			if (client == invalid)
				return std::unexpected(last_error());
			return tcp_stream(client);
		}
	}
};
}

#ifndef CX_DETAIL_BUILD_MODULE
namespace cx::net
{
	using impl::tcp_stream;
	using impl::tcp_listener;
}
#endif
