// (C) 2013 CPPGM Foundation. All Rights Reserved. www.cppgm.org

#pragma once

#include <string>
#include "support/pptoken_io.h"

#include "preprocess/tokens/IPPTokenStream.h"

struct DebugPPTokenStream : IPPTokenStream
{
	void emit_whitespace_sequence() { write_fixed("whitespace-sequence 0 \n"); }

	void emit_new_line() { write_fixed("new-line 0 \n"); }

	void emit_header_name(const std::string& data) { write_token("header-name", data); }

	void emit_identifier(const std::string& data) { write_token("identifier", data); }

	void emit_pp_number(const std::string& data) { write_token("pp-number", data); }

	void emit_character_literal(const std::string& data) { write_token("character-literal", data); }

	void emit_user_defined_character_literal(const std::string& data)
	{
		write_token("user-defined-character-literal", data);
	}

	void emit_string_literal(const std::string& data) { write_token("string-literal", data); }

	void emit_user_defined_string_literal(const std::string& data) { write_token("user-defined-string-literal", data); }

	void emit_preprocessing_op_or_punc(const std::string& data) { write_token("preprocessing-op-or-punc", data); }

	void emit_non_whitespace_char(const std::string& data) { write_token("non-whitespace-character", data); }

	void emit_eof() { write_fixed("eof\n"); }

    bool finish() {
        const bool flushed=cxc::support::byte_output::flush(cxc::support::byte_output::stdout_sink());
        return good_&&flushed;
    }
private:
    bool good_=true;
    template<std::size_t N> void write_fixed(const char (&text)[N]) {
        if(good_)good_=cxc::pptoken_io::fixed(cxc::support::byte_output::stdout_sink(),text);
    }
    template<std::size_t N> void write_token(const char (&type)[N],const std::string& data) {
        if(good_)good_=cxc::pptoken_io::token(type,data);
    }
};
