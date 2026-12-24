# Native classic locales

The freestanding locale header is implemented by cx/locale.hpp and exposed
through `<locale>`, cx/std.hpp and import std. Hosted `<locale>` uses its
underlying standard header. The native implementation does not call a hosted
locale service or load an operating-system locale database.

Named construction accepts C and POSIX, canonically named C. Other names,
including environment-dependent empty names, report an error. A default locale
copies the current native global locale. global() returns the previous locale
and publishes the replacement under the existing runtime wait/wake primitive.
It does not mutate the process C setlocale state.

A locale owns shared immutable facet registries. Facet reference counts allow
the same raw facet to be installed in several registries without double deletion.
refs==0 facets are destroyed when the final containing registry releases them;
refs>0 facets retain externally managed lifetime. Constructor staging retains
an incoming facet before any registry allocation. Locale copies are noexcept.
Facet ids use their unique static object identity without a global index table.
use_facet/has_facet, combine and category-based combinations are available.
Category composition covers the implemented facet groups; user facets with no
category remain in the base registry. Custom/combined locales are unnamed (*).
Named C/POSIX locales compare equal; unnamed copies share their identity.

The classic registry provides char and wchar_t ctype, numpunct and collate:

* ctype supplies classic classification, case conversion, range scanning,
  widen/narrow and the standard two-argument classification/conversion helpers.
  The char specialization accepts a custom 256-entry mask table and honors its
  deletion flag. Case and conversion hooks can be overridden by a derived facet.
* numpunct supplies decimal point, thousands separator, grouping and true/false
  names, including the normal protected virtual customization hooks.
* collate supplies code-unit ordering and transformation, together with its
  ordinary hash member. The comparison functor on locale uses this facet.

Classification and case mapping are ASCII/C-classic. Widening preserves unsigned
byte values; narrowing uses the supplied fallback outside the byte range. This
does not add Unicode collation, UTF decoding, named locale data or Unicode case
folding. Time, money, messages, codecvt, num_get/num_put and byname facet families
are not in the initial native registry. Regex retains its documented classic
traits profile and does not claim arbitrary custom locale-driven matching.

Native ios_base, basic_ios and streambuf store locales. getloc/imbue/pubimbue
propagate an imbued stream locale to its buffer and invoke the buffer's virtual
imbue hook. copyfmt copies the stream locale without changing buffer ownership
or the buffer locale. Buffer and stream move/swap paths preserve their locales.
basic_ios widen/narrow consume the ctype facet. Formatted input and ws/string
extraction use that facet's whitespace classification.

Integer and floating output consume numpunct grouping, thousands separator and
decimal point. boolalpha consumes its true/false names. Formatted extraction
accepts those separators and names, validates grouping from the right, and sets
failbit for malformed groups while preserving the converted numeric value.
Zero/CHAR_MAX grouping entries repeat the preceding group or stop grouping as
appropriate. Wide streams can use native wide separators. Shared-prefix boolean
names are resolved using the matching complete name without consuming the next
delimiter. The existing byte-file content/codecvt boundary remains unchanged.

ios_base::failure derives from the native system_error, with io_errc::stream
and iostream_category entry points. Its message and code have the same owning
copy behavior as the other native errors. A stream exception-mask transition
throws this object when the frontend enables exceptions; the no-exceptions
runtime profile retains terminate dispatch. The advanced original-exception
rethrow rules remain outside the native stream subset. ios_base callback events
are available: imbue observes the new locale, copyfmt sends erase_event to old
registrations before copying and copyfmt_event to copied registrations before
its exception-mask transition, and destruction sends erase_event while the
per-stream extension words remain accessible. The registration chain and
extension words follow native stream move/swap ownership; see runtime-streams.md.

The native format parser accepts the L flag for numeric/bool presentations.
format/format_to/formatted_size/format_to_n have explicit locale overloads; L
uses that locale's numpunct, while presentations without L keep their original
format. Calls without an explicit locale snapshot the native global locale for
localized fields. print uses the same parser/render path. Width and bounded
output length include localized separators. Text/character/pointer L formats
are rejected. number_locale.hpp is the common grouping/translation implementation
used by streams and formatting; it does not replace the self decimal converter.

Unsupported names throw native runtime_error and a missing facet throws
bad_cast when exceptions are enabled. The no-exceptions profile calls terminate.
exception_base.cpp provides the standard exception/bad_exception, bad_cast,
bad_typeid, bad_alloc and bad_array_new_length virtual destructor/what ABI leaves
without pulling host headers into the nostdinc runtime build. These leaves are
assigned to cxlibcpp alongside new.cpp. They also support the owning native
stdexcept/system_error/regex_error messages introduced in earlier components.

Source fixtures under sdk/tests/special cover classic classification and range
operations, owned/custom facets, shared raw facets, refs>0 lifetime, category
composition, global replacement/restoration, stream parsing/output, L formatting,
module consumption and no-exceptions error dispatch. They are registered in sdk/tests/run.py. No build, execution,
hash comparison or validation was performed.
