# S26 — Actual Native translation-unit input observations

The prior S19 selected dependency list and S25 typed module export facts
are real, but selected headers alone cannot distinguish a new header which
would shadow a prior selected include, or a formerly unsuccessful
__has_include request which would now succeed. S26 adds only the required
production evidence for local, context-bound ordinary TU reuse. It is not
a general incremental compiler, persistent compiler cache, package merger
or Strict authorization.

The current driver advertises tuDependencyScope native-tu-dependencies-v1
in its actual version/SDK capability. A one-source Native CPU Linux x86-64
C++ -c invocation can explicitly request --dependency-facts=PATH, alongside
its actual object, existing provider or importer facts, and prior Strict
provider safety receipt if selected. No additional parse or source scan.
S25's existing TSV batch request remains unchanged: its actual group
receipt includes the same dependencyFacts on each distinct per-unit row;
each provider and ordinary consumer is still compiled into its own actual
ELF object. Standalone recompile requests use the same individual provider
or consumer path. Default Strict unknown imported body remains rejected;
the new observation does not admit reuse as a Strict proof.

The actual preprocessor SourceFiles opens the primary before tokenization.
For requested observations only, its real SourceBuffer read gives the raw
bytes (before BOM/newline/translation normalization) to the same existing
SHA-256 algorithm factored from the native image signature implementation,
once per real physical identity. Actual SDK pinned header input uses its
retained exact raw header image, not a reopened substitute. Each actually
opened path records its real device/inode and raw bytes/digest; aliases
reuse the same actual physical image proof. The selected digest is a local
content-identity cache input, not manual artifact hash auditing or a
tamperproof signature. Work counters inputIdentities/inputBytes count
distinct actual read images hashed, not alias appearances or theoretical
source size.

Each actual include search candidate passed to the compiler's existing
open_include_candidate is observed, including selected/failed
__has_include and #include_next searches and headers skipped via include
guards. The attempt count is real. includeProbes records unique absolute
candidate spellings and actual opened boolean; paths keep real traversal
semantics rather than collapsing symlink/.. segments. Every opened
candidate uses an actual input observation when complete. Candidate
misses are not asserted to be nonexistent: CX may reuse a miss only if
its actual current filesystem state proves the supported absent condition.
Unknown or nonregular/permission/linked state may conservatively refuse
reuse. The normal source/headers/lookup environment and actual compiler/
SDK/options context are separately checked by the CX consumer.

Actual volatile __DATE__/__TIME__/__TIMESTAMP__ macro expansion is observed
at the real replacement site, including indirect/pasted macro names; such
a TU is never cacheable. The current resource-embed probe/operation is
explicitly uncacheable/incomplete, not a guessed file dependency closure.
A missing observation, contradictory path outcome or exhausted bound
likewise means no cache admission; the ordinary compile may still produce
its actual object and an incomplete observation. Bounds per TU: 4096
physical identities, 4096 input paths and 4096 unique candidate paths,
1 MiB stored path spelling bytes, 16 MiB total distinct actual raw bytes
digested and 65536 candidate attempts before incomplete. Unrequested
standalone compiles do not allocate an observer or hash inputs.

The report cxc.native-tu-dependencies.v1 / native-tu-dependencies-v1 binds
actual source, object, emitted objectBytes, target, cxxEdition and
strict/ordinary-native route, accepted, complete, cacheable, volatileTime,
resourceEmbed, probeAttempts, inputBytes, inputIdentities, inputs
(path/device/inode/bytes/sha256) and includeProbes (path/opened).
The new standalone evidence is staged with the exact successful object
and existing facts. Prior complete accepted outputs are preserved on a
failed recompile. Batch evidence is staged with the complete S25 product
set as before. It is not accepted as an executable proof by itself.

Public module interface projection for ordinary importer reuse is the
existing actual validated provider typed signature record: module, target,
edition, name/symbol, return and parameter types, C linkage, global-module
attachment and noexcept. Source location and private-function count/body
are not part of that public signature; actual provider recompilation is
still required and the new accepted provider records must agree. This
narrow provider subset has no exported constexpr/inlined body/module
partition ABI; unknown features fail closed. CX's source/build context
validation and relink transaction are separate. No old body certificate
or arbitrary receipt authorizes a new Strict object.

Focused actual direct observation and true CLI tests, including the
above input changes, are recorded below.

## Actual first shared compiler and standalone observations

The genuine S25 configured CXC cache (48,125,606 compressed bytes,
255,641,758 expanded regular-file bytes) was restored with its actual
source mtimes and objects. Formal S25 was the starting reference;
722 existing dependency records had their actual prior absolute task
path relocated. The sole normal incremental build executed 51 C++
compilation actions and one CXC link, rc0, in 33.033689703 seconds,
using -j4 and the actual dependency closure for preprocessing,
source/macro state and report types. No synthetic skipped objects or
new CXC build was required. The real fresh Native SDK installed
38,183,848 bytes, eight headers, two runtime archive members (2984
actual object bytes, 3374 archive bytes) and took 15,192,000 ns of
actual runtime compilation.

The focused direct observation unit passed all nine actual checks
against the production observer object (compile/link 1.239639478 s,
run 0.021446326 s). The independent actual SDK CLI passed all eight
invocations on the first exact compiler:

- Missing optional header: real compile 5,919,896 ns, 984 object bytes;
  three paths, two physical identities, 204 raw input bytes: 168-byte
  main and 36-byte physical header reached by two actual hardlink
  aliases. Four actual include candidate attempts (two opened paths
  and two real failed optional paths). Both aliases retained the actual
  same inode and digest, not duplicate hashed bytes.
- Created optional header: real compile 6,103,460 ns, 984 object bytes;
  three physical identities/four input paths, 227 raw bytes, four
  attempts and three distinct candidate paths including the now-true
  optional probe. The successful existence check and actual include
  reused the same physical input image.
- Real 36-byte header edit with the exact previous mtime restored:
  compile 5,694,090 ns, unchanged raw byte count and inode, a genuinely
  different compiler-observed raw content identity; both aliases agree
  on that new identity. Internal native link rc0 in 2,932,472 ns; actual
  executable returned 43 at 276,492 ns. No manually recomputed digest.
- Invalid source actual failure rc1 in 4,815,585 ns, previous complete
  object and dependency report unchanged.
- Actual pasted volatile time macro: compile rc0, 5,504,397 ns, 71
  actual raw bytes, cacheable false/volatileTime true/complete true.
  Actual C++26 resource-existence probe: compile rc0 5,013,725 ns,
  93 actual raw bytes, resourceEmbed true/complete false/cacheable false.

Affected S25 actual two-provider/two-consumer batch regression passed
11/11, including independent actual ELF/BMI read-back and link/run42.
The first and recovered batch each produced four separate objects
7328 bytes and physically read two BMIs with three actual borrowed
lookups. All four nested TU observations report their actual source
image and emitted object independently: provider raw bytes 171 and 95
/ object bytes 2840 and 2392, safety route strict; ordinary
consumer raw bytes 86 and 117 / object bytes 968 and 1128. One physical
identity per source, no include attempts for those actual headerless
sources. The observation's cacheable flag describes only its complete
deterministic dependency identity, not permission to reuse a Strict
certificate. Standalone actual provider 17/17, importer 18/18 and
installed SDK S19 module-bearing typed facts 9/9 (explicit non-process
audit route) passed. No affected product correction or duplicate
compiler build. CX actual incremental hit/recompile/relink receipts
are measured separately by the joint workload.
