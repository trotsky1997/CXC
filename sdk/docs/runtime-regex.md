# Native regular expressions

The freestanding `<regex>` overlay uses the SDK's own compiler and matcher.
It is also available through `cx/std.hpp`, `import std`, and `cx/regex.hpp`.
Hosted `<regex>` retains include_next. The implementation is header-only and
does not delegate parsing, matching or character classes to the host library.

`std::basic_regex<char>` and `std::basic_regex<wchar_t>` own an immutable compiled
program. Copying a regex shares that program; assigning another expression
does not change existing copies. Default construction has no expression and
matches nothing. Explicit construction from an empty pattern can match an
empty range. Assignment stages compilation before replacing the prior program.

The supported grammar is an explicit ECMAScript subset:

* literals, dot, concatenation and ordered alternation;
* capturing groups and noncapturing `(?:...)` groups;
* greedy or lazy `*`, `+`, `?`, `{m}`, `{m,}` and `{m,n}`;
* bracket ranges, inverted brackets, classic POSIX class names,
  and d/D, s/S, w/W escapes;
* beginning/end anchors, b/B word boundaries, multiline anchors;
* control, hex and Unicode-code-unit escapes, and backreferences to preceding
  completed capturing groups.

Matching uses a native instruction program with scoped capture snapshots.
Alternative failure restores captures and cursor positions. Repeated groups
clear the enclosed capture slots before a new iteration. A progress instruction
rejects a zero-length optional iteration, allowing nested nullable repetitions
to exit instead of repeating indefinitely. Greedy/lazy splits preserve their
requested order. `nosubs` treats groups as noncapturing; `icase` performs classic
ASCII case folding. `optimize` is accepted as a hint without selecting another
engine.

Character classification is deterministic ASCII/C-classic. A char expression
operates on bytes, including UTF-8 bytes and embedded NULs supplied with an
explicit length. A wchar_t expression operates on native wchar_t code units.
The matcher does not interpret UTF-8 as Unicode scalars or provide Unicode
case folding. Dot excludes line terminators. Backreference comparison follows
the same case-folding option as literal matching.

`regex_match` consumes the complete supplied range; `regex_search` finds the
first start position with a match. Both support pointer ranges, native string
overloads and bidirectional iterators, including the native linked containers.
`sub_match` and `match_results` borrow the original input iterators; only `.str()`
creates owned text. Capture positions, prefix/suffix, unmatched captures and
ready/empty state are available. Overloads that would retain iterators into an
rvalue string are deleted. The current native result allocator and traits
profiles are std::allocator and the SDK's classic regex_traits.

Each compiled expression has explicit limits. Defaults are 4096 pattern units,
32768 instructions, 128 captures, nesting depth 128, bounded repetition count
1024, 1048576 input units, 1000000 executed instructions across a search, and
1024 saved backtracking states. Exhausting a limit is an error, rather than an
ordinary false match. Heap allocation failures remain governed by the SDK's
allocation profile.

Standard construction/matching errors throw native regex_error when exceptions
are enabled, or call terminate in the no-exceptions profile. Applications that
need errors as values can use:

```cpp
auto expression = cx::regex::try_compile(std::string_view("([a-z]+)-([0-9]+)"));
std::cmatch match;
if (expression) {
    const char text[] = "item-42";
    auto result = cx::regex::try_match(text, text + 7, match, *expression);
    if (result && *result) {
        // match[1].str() == "item", match[2].str() == "42"
    }
}
```

try_compile accepts optional syntax flags and cx::regex::limits; try_match and
try_search return expected<bool, regex_constants::error_type>. Syntax and
execution errors are separate from a successful false match. The normal
standard APIs use the same compiler and execution path.

POSIX/awk/grep grammar selection, locale/collation, custom traits, lookaround,
named groups and forward/self backreferences are outside this subset. They
report a regex error rather than being silently interpreted as another grammar.
regex_token_iterator supplies ordered capture selection and delimiter splitting.
Selectors are owned, may be supplied as an int, vector, initializer list or int
array, and -1 selects unmatched prefixes. A remaining nonempty suffix is emitted
once after the final match when any selector is -1. If no match exists, -1 emits
the entire input once, including an empty input range; an empty trailing suffix
after a real match is omitted. Iterator copies keep independent selection and
match positions. cx::regex::try_tokens and try_advance preserve the error-as-value
path. Invalid indices below -1 report error_backref.

`regex_iterator` is an independent, copyable forward iterator. Copies retain
their own match/cursor state and share only the immutable input snapshot and
compiled program. Results still borrow the original input iterators. Captured
program ownership keeps the selected compiled expression stable while walking
it. After an empty match the iterator first attempts a continuous nonempty
match at the same position; if none exists it advances one code unit. Empty
matches at the input end terminate on the next increment. Match positions stay
relative to the original input, and the prefix starts at the preceding match
end. `cx::regex::try_begin` and try_advance return errors as expected values.

match_results::format and regex_replace support default dollar formatting:
whole match ($& or $0), one/two-digit captures, prefix ($`), suffix ($'), and
literal dollar ($$). Out-of-range capture references emit no text. Sed mode
supports &, backslash-number references and escaped literal characters.
regex_replace supports format_no_copy and format_first_only and has string,
pointer and output-iterator overloads. It uses the same empty-match iteration
path, preserving unmatched input when advancing past an empty result. Output
iterator overloads write exactly the replacement sequence without adding a
terminating NUL.

Implementation headers are regex_constants.hpp, regex_compile.hpp,
regex_execute.hpp, regex_iteration.hpp, regex_token.hpp and regex.hpp. Source fixtures under sdk/tests/special cover
ownership, parse errors, range/group syntax, greediness, captures, nullable
repeats, backtracking, linked input, embedded NULs, budgets, modules and
no-exceptions failure dispatch, independent iteration and replacement formatting.
They are registered in sdk/tests/run.py.
sdk/examples/regex_native.cpp is a normal standard-header consumer. This batch
contains implementation and test sources only; no compilation, test execution
or validation was performed.
