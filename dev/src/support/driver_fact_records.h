// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <cstring>
#include "driver_quoted_string.h"
#include "../preprocess/lexer/char_classes.h"

namespace cxc::support {
inline bool is_simple_json_escape(unsigned char c) noexcept
{
    switch(c){
    case '"':case '\\':case '/':case 'b':case 'f':case 'n':case 'r':case 't':
        return true;
    default:return false;
    }
}

inline bool text_bytes(const std::string& value)
{
	for (size_t i = 0; i < value.size();)
	{
		size_t n = utf8_length(value, i);
		if (!n || !value[i])
			return false;
		i += n;
	}
	return true;
}


// Validate the compact record grammar emitted by the pinned C++ frontend
// before embedding anything in the driver's one JSON document. A partial
// record after an interrupted compiler must not invalidate the envelope.
class FactRecords
{
	const std::string& bytes;
	size_t pos;

	bool take(char c)
	{
		while (pos < bytes.size() && (bytes[pos] == ' ' || bytes[pos] == '\t'))
			++pos;
		if (pos == bytes.size() || bytes[pos] != c)
			return false;
		++pos;
		return true;
	}

	bool token(const char* expected)
	{
		const size_t n = std::strlen(expected);
		if (bytes.compare(pos, n, expected) != 0)
			return false;
		pos += n;
		return true;
	}

	bool string_body()
	{
		while (pos < bytes.size())
		{
			unsigned char c = bytes[pos++];
			if (c == '"')
				return true;
			if (c < 32)
				return false;
			if (c != '\\')
				continue;
			if (pos == bytes.size())
				return false;
			char escape = bytes[pos++];
			if (escape == 'u')
			{
				for (int n = 0; n < 4; ++n)
					if (pos == bytes.size() || !IsHexDigit(static_cast<unsigned char>(bytes[pos++])))
						return false;
			}
			else if (!is_simple_json_escape(static_cast<unsigned char>(escape)))
				return false;
		}
		return false;
	}

	bool value(unsigned depth)
	{
		if (depth > 32)
			return false;
		if (take('"'))
			return string_body();
		bool object = take('{');
		if (object || take('['))
		{
			char end = object ? '}' : ']';
			if (take(end))
				return true;
			do
			{
				if (object && (!take('"') || !string_body() || !take(':')))
					return false;
				if (!value(depth + 1))
					return false;
			} while (take(','));
			return take(end);
		}
		if (token("true") || token("false") || token("null"))
			return true;
		if (pos < bytes.size() && bytes[pos] == '-')
			++pos;
		if (pos == bytes.size() || bytes[pos] < '0' || bytes[pos] > '9')
			return false;
		if (bytes[pos++] != '0')
			while (pos < bytes.size() && bytes[pos] >= '0' && bytes[pos] <= '9')
				++pos;
		return true;
	}

public:
	explicit FactRecords(const std::string& input) : bytes(input), pos(0) {}

	bool valid()
	{
		if (!text_bytes(bytes))
			return false;
		const char prefix[] = "{\"schema\": \"cxc.diagnostic-facts.v1\", \"kind\": \"diagnostic\",";
		while (pos < bytes.size())
			if (bytes.compare(pos, sizeof(prefix) - 1, prefix) || !value(0) || !take('\n'))
				return false;
		return true;
	}
};

struct DiagnosticSeparatorWork { std::size_t examined=0,replaced=0; };

// The captured record separators are literal LF bytes. Counted traversal
// preserves every other byte, including NUL and high bits, without allocation.
template<bool Measure=false>
void replace_diagnostic_separators(std::string& bytes,DiagnosticSeparatorWork* work=nullptr) noexcept
{
    if constexpr(Measure){if(!work)return;}
    const auto n=bytes.size();
    for(std::size_t i=0;i<n;++i){
        if constexpr(Measure)++work->examined;
        if(bytes[i]=='\n'){
            bytes[i]=',';
            if constexpr(Measure)++work->replaced;
        }
    }
}

// The actual caller has already passed FactRecords::valid(). Keep the
// empty record list valid; refuse a missing terminal separator unchanged.
template<bool Measure=false>
bool join_diagnostic_records(std::string& bytes,DiagnosticSeparatorWork* work=nullptr) noexcept
{
    if constexpr(Measure){if(!work)return false;}
    if(bytes.empty())return true;
    if(bytes.back()!='\n')return false;
    bytes.pop_back();
    replace_diagnostic_separators<Measure>(bytes,work);
    return true;
}
} // namespace cxc::support
