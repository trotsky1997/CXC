// Offline native lexer property checks. Pass the official Unicode 18
// NormalizationTest.txt, DerivedCoreProperties.txt, PropList.txt, DerivedName.txt and NameAliases.txt.
#include "support/unicode/identifier.h"
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using View = std::string_view;
View take(View& s, char sep)
{
	auto n = s.find(sep);
	View part = s.substr(0, n);
	s.remove_prefix(n == View::npos ? s.size() : n + 1);
	while (!part.empty() && (part.front() == ' ' || part.front() == '\t'))
		part.remove_prefix(1);
	while (!part.empty() && (part.back() == ' ' || part.back() == '\t' || part.back() == '\r'))
		part.remove_suffix(1);
	return part;
}
unsigned hex(View token)
{
	unsigned value{};
	auto end = token.data() + token.size();
	auto [stop, ec] = std::from_chars(token.data(), end, value, 16);
	if (ec != std::errc{} || stop != end || value >= 0x110000)
		throw std::runtime_error("bad UCD code point");
	return value;
}
template<class F>
void rows(const char* path, View banner, F f)
{
	std::ifstream input(path);
	std::string line;
	if (!std::getline(input, line) || line.find(banner) == std::string::npos)
		throw std::runtime_error("expected the Unicode 18.0.0 reference file");
	for (unsigned num = 2; std::getline(input, line); ++num)
	{
		View raw(line), row = take(raw, '#');
		if (!row.empty() && row.front() != '@')
			f(row, num);
	}
	if (!input.eof())
		throw std::runtime_error("read failure");
}
bool normal(View text)
{
	unicode::NfcCheck check;
	while (!text.empty())
	{
		auto token = take(text, ' ');
		if (token.empty())
			continue;
		auto c = hex(token);
		if (!check.append(c, unicode::Properties(c)))
			return false;
	}
	return check.normalized();
}
}

int main(int argc, char** argv)
try
{
	if (argc != 6)
		throw std::runtime_error("need NormalizationTest, DerivedCoreProperties, PropList, DerivedName, NameAliases");
	unsigned failures = 0, decisions = 0;
	rows(argv[1], "NormalizationTest-18.0.0", [&](View row, unsigned num) {
		std::array<View, 5> cols;
		for (auto& c : cols)
		{
			c = take(row, ';');
			if (c.empty())
				throw std::runtime_error("incomplete normalization row");
		}
		for (int i = 0; i < 5; ++i)
		{
			// Columns 1..3 normalize to column 2, columns 4..5 to 4.
			const bool expected = cols[i] == cols[i < 3 ? 1 : 3];
			if (normal(cols[i]) != expected && ++failures <= 12)
				std::cerr << "NFC disagreement at " << num << "/" << i + 1 << " (" << cols[i] << ")\n";
			++decisions;
		}
	});
	std::vector<unsigned char> reference(0x110000);
	auto property = [&](View row, unsigned) {
		auto span = take(row, ';'), name = take(row, ';');
		unsigned bits = name == "XID_Start"     ? 1
			: name == "XID_Continue"            ? 2
			: name == "ID_Compat_Math_Start"    ? 4
			: name == "ID_Compat_Math_Continue" ? 8
												: 0;
		if (!bits)
			return;
		auto lo = hex(take(span, '.')), hi = span.empty() ? lo : hex(span.substr(1));
		if (hi < lo)
			throw std::runtime_error("inverted range");
		for (auto i = lo; i <= hi; ++i)
			reference[i] |= bits;
	};
	rows(argv[2], "DerivedCoreProperties-18.0.0", property);
	rows(argv[3], "PropList-18.0.0", property);
	unsigned start = 0, tail = 0;
	for (unsigned i = 128; i < reference.size(); ++i)
	{
		auto p = unicode::Properties(i);
		const auto r = reference[i];
		if ((p.identifier_start(false) != bool(r & 1) || p.identifier_continue(false) != bool(r & 2) ||
				p.identifier_start(true) != bool(r & 5) || p.identifier_continue(true) != bool(r & 10)) &&
			++failures <= 12)
			std::cerr << "identifier disagreement U+" << std::hex << i << std::dec << "\n";
		start += bool(r & 4);
		tail += bool(r & 8);
	}
	unsigned names = 0;
	auto named = [&](View row, unsigned) {
		auto span = take(row, ';'), name = take(row, ';');
		auto lo = hex(take(span, '.')), hi = span.empty() ? lo : hex(span.substr(1));
		for (unsigned i = lo; i <= hi; ++i)
		{
			std::string spelling(name);
			if (spelling.back() == '*')
			{
				std::ostringstream out;
				out << std::uppercase << std::hex << i;
				spelling.replace(spelling.size() - 1, 1, out.str());
			}
			uint32_t cp{};
			if ((!unicode::NamedCharacter(spelling.data(), spelling.size(), cp) || cp != i) && ++failures <= 12)
				std::cerr << "name mismatch " << spelling << " for " << i << "\n";
			++names;
		}
	};
	rows(argv[4], "DerivedName-18.0.0", named);
	rows(argv[5], "NameAliases-18.0.0", named);
	for (View wrong : { "", "LATIN CAPITAL LETTER A ", "linear b syllable b008 a", "CJK UNIFIED IDEOGRAPH-04E00",
			 "CJK UNIFIED IDEOGRAPH-4e00", "CJK UNIFIED IDEOGRAPH-4DC0", "HANGUL SYLLABLE GAA", "NBS P" })
	{
		uint32_t cp;
		if (unicode::NamedCharacter(wrong.data(), wrong.size(), cp) && ++failures <= 12)
			std::cerr << "unknown name accepted " << wrong << "\n";
	}
	if (decisions < 100000 || names < 150000 || !start || !tail)
		throw std::runtime_error("incomplete reference data");
	std::cout << "{\"unicode\":\"18.0.0\",\"nfc\":" << decisions << ",\"codePoints\":" << reference.size() - 128
			  << ",\"mathStart\":" << start << ",\"mathContinue\":" << tail << ",\"names\":" << names
			  << ",\"failures\":" << failures << "}\n";
	return failures ? 1 : 0;
}
catch (const std::exception& e)
{
	std::cerr << e.what() << "\n";
	return 2;
}
