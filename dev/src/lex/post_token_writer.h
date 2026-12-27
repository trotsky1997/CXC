// Output format of DebugPostTokenOutputStream from the CPPGM PA2 starter code
// (C) 2013 CPPGM Foundation www.cppgm.org. See NOTICE.

#pragma once

#include <cstdint>
#include <string>

#include "lex/post_token.h"
#include "support/byte_output.h"

// Writes tokens in the PA2 posttoken text format, one line per token. This
// is a tool view: the compiler consumes PostToken directly. Output collects
// in a buffer that is written out when it grows large, on flush() and on
// destruction.
class PostTokenWriter
{
public:
	// The selected sink is an actual Native OutputStream. Hosted
	// maintenance keeps its real ostream; no Native stream facade.
#if __STDC_HOSTED__
	using Sink = std::ostream;
#else
	using Sink = cx::native::OutputStream;
#endif
	explicit PostTokenWriter(Sink& out);
	~PostTokenWriter();

	bool write(const PostToken& token);
	// Appends a line of other text, such as a dump's header records.
	bool write_line(const std::string& text);
	bool flush();

private:
	void append(const char* text);
	void append(const char* text, uint32_t length);
	void append(const TokenSpelling& spelling) { append(spelling.text, spelling.length); }
	void append_type_and_value(const PostToken& token);
	void append_ud_prefix(const PostToken& token);

	Sink& out_;
	std::string buffer_;
	bool good_ = true;
};
