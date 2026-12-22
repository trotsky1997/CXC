# Portable source checkouts

Current HEAD stores the PA38 written-backslash header payloads under portable
tracked IDs in `pa38/tests/general/header-fixtures/`. Their original bytes are
unchanged. A per-test `.header-fixtures` companion directs the existing
maintainer harness to create the original literal header names in a fresh
owned temporary directory on a supporting filesystem. The original test
source, LowIR references, status and Wasm expectations remain unchanged.

This specific header-name spelling is a CXC preprocessing contract, not an
ISO C portability claim. See [PA38's include rules](../pa38/README.md) and
[WG14 DR 324](https://www.open-std.org/jtc1/sc22/wg14/www/docs/dr_324.htm).
The harness records an explicit capability skip when a native Windows
environment or its temporary filesystem cannot represent a backslash in one
filename. It does not substitute a directory separator for that filename.
Ordinary quoted, computed, physical-source and header-query fixtures retain
their existing coverage.

The payload directory has a scoped `.gitattributes` rule disabling text
conversion for these byte-preserved inputs. The repository root also declares
LF checkout for `dev/**` using `text=auto`, and for the text `cx.toml` manifest.
The existing `sdk/**` LF policy remains. Automatic text detection preserves
binary files under `dev/`; the rule does not force binary payloads to text.

These tracked rules keep the native implementation inputs identical when
Windows Git's system `core.autocrlf=true` is in effect. No global Git setting,
filesystem protection setting, permission or compiler input spelling needs
changing. Git objects and old revisions retain their original contents;
checking out a historical revision retains that revision's path layout.

This change affects source layout and maintainer fixture setup. It does not
alter the C or C++ frontend, GNU patches, runtime, ABI or bundled Cpp2 component.
Validation of this change is separate from whole-toolchain bootstrap and
release validation.
