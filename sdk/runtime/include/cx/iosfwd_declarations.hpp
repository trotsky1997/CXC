// SPDX-License-Identifier: Apache-2.0
#pragma once
// Physical shared declaration catalog; no stream/type-trait/state
// definitions, host bits headers, I/O body, or allocation.
namespace std {
// Declarations only: selected char/string definitions may follow or have
// been seen already. In particular, basic_string's defaults are defined
// by its actual selected string header, not repeated here.
template<class C> struct char_traits;
template<class T> class allocator;
template<class C, class Traits, class Alloc> class basic_string;
class ios_base;
template<class C, class Traits = char_traits<C>> class basic_ios;
template<class C, class Traits = char_traits<C>> class basic_streambuf;
template<class C, class Traits = char_traits<C>> class basic_ostream;
template<class C, class Traits = char_traits<C>> class basic_istream;
template<class C, class Traits = char_traits<C>> class basic_iostream;
template<class C, class Traits = char_traits<C>, class Alloc = allocator<C>> class basic_stringbuf;
template<class C, class Traits = char_traits<C>, class Alloc = allocator<C>> class basic_istringstream;
template<class C, class Traits = char_traits<C>, class Alloc = allocator<C>> class basic_ostringstream;
template<class C, class Traits = char_traits<C>, class Alloc = allocator<C>> class basic_stringstream;
template<class C, class Traits = char_traits<C>, class Alloc = allocator<C>> class basic_syncbuf;
template<class C, class Traits = char_traits<C>, class Alloc = allocator<C>> class basic_osyncstream;
template<class C, class Traits = char_traits<C>> class basic_filebuf;
template<class C, class Traits = char_traits<C>> class basic_ifstream;
template<class C, class Traits = char_traits<C>> class basic_ofstream;
template<class C, class Traits = char_traits<C>> class basic_fstream;
template<class C, class Traits = char_traits<C>> class basic_spanbuf;
template<class C, class Traits = char_traits<C>> class basic_ispanstream;
template<class C, class Traits = char_traits<C>> class basic_ospanstream;
template<class C, class Traits = char_traits<C>> class basic_spanstream;
using ios = basic_ios<char>; using wios = basic_ios<wchar_t>;
using streambuf = basic_streambuf<char>; using wstreambuf = basic_streambuf<wchar_t>;
using ostream = basic_ostream<char>; using wostream = basic_ostream<wchar_t>;
using istream = basic_istream<char>; using wistream = basic_istream<wchar_t>;
using iostream = basic_iostream<char>; using wiostream = basic_iostream<wchar_t>;
using stringbuf = basic_stringbuf<char>; using wstringbuf = basic_stringbuf<wchar_t>;
using istringstream = basic_istringstream<char>; using wistringstream = basic_istringstream<wchar_t>;
using ostringstream = basic_ostringstream<char>; using wostringstream = basic_ostringstream<wchar_t>;
using stringstream = basic_stringstream<char>; using wstringstream = basic_stringstream<wchar_t>;
using syncbuf = basic_syncbuf<char>; using wsyncbuf = basic_syncbuf<wchar_t>;
using osyncstream = basic_osyncstream<char>; using wosyncstream = basic_osyncstream<wchar_t>;
using filebuf = basic_filebuf<char>; using wfilebuf = basic_filebuf<wchar_t>;
using ifstream = basic_ifstream<char>; using wifstream = basic_ifstream<wchar_t>;
using ofstream = basic_ofstream<char>; using wofstream = basic_ofstream<wchar_t>;
using fstream = basic_fstream<char>; using wfstream = basic_fstream<wchar_t>;
using spanbuf = basic_spanbuf<char>; using wspanbuf = basic_spanbuf<wchar_t>;
using ispanstream = basic_ispanstream<char>; using wispanstream = basic_ispanstream<wchar_t>;
using ospanstream = basic_ospanstream<char>; using wospanstream = basic_ospanstream<wchar_t>;
using spanstream = basic_spanstream<char>; using wspanstream = basic_spanstream<wchar_t>;
} // namespace std
