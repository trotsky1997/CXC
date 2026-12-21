#include "lex/ud_suffix.h"

#include "preprocess/lexer/char_classes.h"
#include "support/unicode/utf8.h"
#include "support/unicode/identifier.h"

bool IsUserDefinedSuffix(const char* text, uint32_t length, bool reserved, bool cxx23)
{
	// A pp-number keeps suffixes attached until phase 7. Apply the same
	// profile as the lexer, including NFC across ASCII / Unicode boundaries.
	if (cxx23 && length && (text[0] == '_' || reserved))
	{
		const unsigned char* bytes = reinterpret_cast<const unsigned char*>(text);
		unsigned first = 0;
		while (first < length && bytes[first] < 0x80)
		{
			if (first == 0 ? !IsIdentifierStart(bytes[first]) : !IsIdentifierContinue(bytes[first]))
				return false;
			++first;
		}
		if (first == length)
			return true;
		unicode::NfcCheck check;
		if (first)
			check.append(bytes[first - 1], {});
		for (unsigned i = first; i < length;)
		{
			const Utf8Decoded c = DecodeUtf8(bytes + i, length - i);
			if (c.status != Utf8DecodeStatus::Ok)
				return false;
			const auto p = unicode::Properties(c.code_point);
			if (c.code_point < 0x80 ? !IsIdentifierContinue(c.code_point)
					: i == 0        ? !p.identifier_start(true)
									: !p.identifier_continue(true))
				return false;
			if (!check.append(c.code_point, p))
				return false;
			i += c.length;
		}
		return check.normalized();
	}
	if (length == 0 || (text[0] != '_' && !(reserved && IsIdentifierStart(static_cast<unsigned char>(text[0])))))
		return false;
	const unsigned char* bytes = reinterpret_cast<const unsigned char*>(text);
	for (uint32_t i = 1; i < length;)
	{
		if (bytes[i] < 0x80)
		{
			if (!IsIdentifierContinue(bytes[i]))
				return false;
			++i;
			continue;
		}
		const Utf8Decoded c = DecodeUtf8(bytes + i, length - i);
		if (c.status != Utf8DecodeStatus::Ok || !IsIdentifierContinue(static_cast<int32_t>(c.code_point)))
			return false;
		i += c.length;
	}
	return true;
}
