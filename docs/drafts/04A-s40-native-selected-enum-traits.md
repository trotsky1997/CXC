# S40 CP52 selected enumeration type traits

Actual original CX main CP51 crossed arithmetic and stopped at
JSON4951:27 std::is_enum<EnumType>::value, 3.917125282 s rc1, no
object/link/target. Raw
/evidence/S40/receipts/cx-entry-selected-g1-cp51-arithmetic.
The same enumeration from_json overload uses underlying_type at 4954,
reverse to_json uses both at 5991/5994 and chooses the integer signedness.
Real existing CXC GnuTrait::IsEnum checks actual enum type kind and
Analyzer::trait_type(__underlying_type) yields the actual underlying integer
type, not a fabricated conversion. The selected wrapper instantiates the
transform only for enum T, leaving no member type for non-enums.
Primary [meta.unary.cat]/[meta.trans.other]:
https://eel.is/c++draft/meta.unary.cat
https://eel.is/c++draft/meta.trans.other
No new aliases, header counts, or vendor changes.

Fixture 59 source assertions: actual fixed/implicit/scoped/unscoped/opaque
underlying choices on Linux x64, cv and category negatives, nonenum no-member
SFINAE detection, actual signed/unsigned underlying conversion at narrow and
64-bit endpoints with four roundtrips and no trait side effects. Deliberate
false assertion and actual nonenum no-member misuse refuse; same-source
Strict remains unproved. Target42 via actual ordinary Native compile,
typed/dependency facts and validated internal link. No broad trait/enum/JSON
or Strict admission. Matching installed positive only then sole original
main causal probe. Isolated until CP51 exact both remote pushes; no compiler
or target yet.

## Actual selected source gate

Final matching CP51 SDK first ordinary Native direct 6/6, raw
/evidence/S40/receipts/selected-enum-traits-source. Compile 0.351116928 s,
5536 B ELF object/13 genuine inputs, 59 assertions/5398 B actual selected
wrapper. Internal link 0.241589675 s, 2 objects/36 relocations/8192 B
validated image, 29 archive members decoded/zero selected. Target42
0.008896538 s, two signed and two unsigned enum conversions, four exact
endpoint roundtrips and zero trait effects. False category rc1
0.220556785 s, nonenum no-member misuse rc1 0.253874295 s, same-source
Strict refusal rc1 0.555569854 s, no negative objects. No broad Strict
claim; matching installed positive only later, no direct repeats.

## Matching installed and original CX frontier

Actual matching CP52 installed positive 3/3, raw
/evidence/S40/receipts/selected-enum-traits-installed. Compile
0.458985777 s, 5536 B ELF object/13 inputs/59 assertions/5398 B installed
wrapper; internal link 0.270627137 s, 2 objects/36 relocations/8192 B
validated image, 29 archive members decoded/zero selected. Target42
0.006806693 s, two signed and two unsigned/four endpoint roundtrips and
zero trait effects. No previous direct negatives repeated. Actual sole
original CX main crossed enum serialization to nlohmann/json.hpp:5084:20
undeclared name, actual std::inserter(ret, end(ret)), 3.969475100 s rc1,
no object/link/target/fallback. Raw
/evidence/S40/receipts/cx-entry-selected-g1-cp52-enum-traits.
