// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "net.hpp"
#include <charconv>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace cx::http::impl
{
struct response
{
	int status = 0;
	std::vector<std::pair<std::string, std::string>> headers;
	std::string body;
	bool ok() const noexcept { return status >= 200 && status < 300; }
};

inline std::string lower(std::string_view s)
{
	std::string out(s);
	for (auto& c : out)
		if (c >= 'A' && c <= 'Z')
			c = char(c + ('a' - 'A'));
	return out;
}

inline bool clean(std::string_view s, bool spaces = false)
{
	for (unsigned char c : s)
		if (c == 127 || c < (spaces ? 32 : 33))
			return false;
	return true;
}

inline bool number(std::string_view token, std::size_t& n, int radix = 10)
{
	if (token.empty())
		return false;
	auto end = token.data() + token.size();
	auto read = std::from_chars(token.data(), end, n, radix);
	return read.ec == std::errc{} && read.ptr == end;
}

// Parse a complete close-delimited GET response. The supported transfer
// codings are identity and chunked. Reject ambiguous lengths and folded fields.
inline std::expected<response, std::error_code> parse_response(std::string_view wire,
                                                              std::size_t limit = 8 * 1024 * 1024)
{
	const auto bad = std::unexpected(std::make_error_code(std::errc::protocol_error));
	const auto large = std::unexpected(std::make_error_code(std::errc::message_size));
	response r;
	const auto end = wire.find("\r\n\r\n");
	if (end == wire.npos)
		return bad;
	if (end > 65536)
		return large;
	auto head = wire.substr(0, end + 2);
	wire.remove_prefix(end + 4);
	auto line = head.substr(0, head.find("\r\n"));
	if (line.size() < 13 || (!line.starts_with("HTTP/1.0 ") && !line.starts_with("HTTP/1.1 ")) ||
	    line[12] != ' ' || !clean(line, true))
		return bad;
	std::size_t code = 0;
	if (!number(line.substr(9, 3), code) || code < 200 || code > 599)
		return bad;
	r.status = int(code);
	head.remove_prefix(line.size() + 2);
	bool sized = false, chunked = false;
	std::size_t length = 0;
	while (!head.empty())
	{
		line = head.substr(0, head.find("\r\n"));
		head.remove_prefix(line.size() + 2);
		auto split = line.find(':');
		if (split == line.npos || !split)
			return bad;
		auto key = lower(line.substr(0, split));
		if (key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789!#$%&'*+-.^_" "\x60" "|~") != key.npos)
			return bad;
		auto field = line.substr(split + 1);
		while (!field.empty() && (field.front() == ' ' || field.front() == '\t'))
			field.remove_prefix(1);
		while (!field.empty() && (field.back() == ' ' || field.back() == '\t'))
			field.remove_suffix(1);
		if (!clean(field, true))
			return bad;
		if (key == "content-length")
		{
			if (sized || chunked || !number(field, length))
				return bad;
			sized = true;
		}
		if (key == "transfer-encoding")
		{
			if (sized || chunked || lower(field) != "chunked")
				return bad;
			chunked = true;
		}
		r.headers.emplace_back(std::move(key), field);
	}
	if (r.status == 204 || r.status == 304)
	{
		if (!wire.empty() || (r.status == 204 && (chunked || (sized && length))))
			return bad;
		return r;
	}
	if (!chunked)
	{
		if (sized && wire.size() != length)
			return bad;
		if (wire.size() > limit)
			return large;
		r.body = wire;
		return r;
	}
	for (;;)
	{
		auto eol = wire.find("\r\n");
		if (eol == wire.npos || eol > 1024)
			return bad;
		auto spec = wire.substr(0, eol);
		if (!clean(spec, true) || !number(spec.substr(0, spec.find(';')), length, 16))
			return bad;
		wire.remove_prefix(eol + 2);
		if (length > limit - r.body.size())
			return large;
		if (length > wire.size() || !wire.substr(length).starts_with("\r\n"))
			return bad;
		r.body.append(wire.substr(0, length));
		wire.remove_prefix(length + 2);
		if (!length)
		{
			if (!wire.empty())
				return bad;
			return r;
		}
	}
}

// Bounded, blocking HTTP/1.1 for cleartext services. The host is a name or
// unbracketed address, never a URL. TLS and redirects are not inferred.
inline std::expected<response, std::error_code> get(const std::string& host, std::uint16_t port,
                                                   std::string_view target = "/",
                                                   std::size_t limit = 8 * 1024 * 1024)
{
	if (host.empty() || host.size() > 255 || !clean(host) ||
	    host.find_first_of("[]/@?#\\") != host.npos ||
	    !target.starts_with("/") || target.size() > 8192 || !clean(target) ||
	    target.find('#') != target.npos || limit > 256 * 1024 * 1024)
		return std::unexpected(std::make_error_code(std::errc::invalid_argument));
	auto io = net::impl::tcp_stream::connect(host, port);
	if (!io)
		return std::unexpected(io.error());
	if (auto timeout = io->io_timeout(15000); !timeout)
		return std::unexpected(timeout.error());
	std::string authority = host.find(':') != host.npos ? "[" + host + "]" : host;
	if (port != 80)
		authority += ":" + std::to_string(port);
	auto message = "GET " + std::string(target) + " HTTP/1.1\r\nHost: " + authority +
	               "\r\nConnection: close\r\nAccept-Encoding: identity\r\n\r\n";
	if (auto send = io->send_all(message); !send)
		return std::unexpected(send.error());
	std::string wire;
	for (;;)
	{
		char bytes[8192];
		auto count = io->read_some(bytes, sizeof(bytes));
		if (!count)
			return std::unexpected(count.error());
		if (!*count)
			break;
		if (wire.size() + *count > limit + 131072)
			return std::unexpected(std::make_error_code(std::errc::message_size));
		wire.append(bytes, *count);
	}
	return parse_response(wire, limit);
}
}

#ifndef CX_DETAIL_BUILD_MODULE
namespace cx::http
{
	using impl::response;
	using impl::parse_response;
	using impl::get;
}
#endif
