# Native filesystem and error objects

The native SDK supplies `<filesystem>`, `<system_error>` and `<stdexcept>` from
its own runtime headers. `cx/std.hpp` and `import std` expose the same APIs.
Hosted overlays use `include_next`. No host filesystem library or host FILE
implementation is used by these operations.

`std::filesystem::path` owns its native text: bytes on Linux64, UTF-16 wchar_t
units on Windows64. Narrow Windows inputs and narrow string observers use
UTF-8. UTF-8/16/32 and wide conversions reject malformed encodings; Linux
native byte paths remain byte-preserving. The native Windows wstring observer
preserves the original native units. Embedded NULs remain representable in a
path but filesystem operations reject them instead of opening a truncated
name. Device-prefixed Windows paths pass to the OS as explicit native paths;
the lexical decomposition subset covers ordinary drive and UNC paths.

The path API includes joining/concatenation, decomposition, filename/extension
replacement, native/generic observers, bidirectional component iteration,
comparison, lexical normalization and lexical relative/proximate operations.
Redundant separators do not create extra ordinary components. A trailing
separator produces a final empty component. These lexical functions do not
resolve symbolic links or assert filesystem existence.

The following operation overloads are provided, including error_code overloads:

* status and symlink_status; exists and file-type predicates;
* file_size, hard_link_count and equivalent;
* create_directory, create_directories, remove and rename;
* resize_file and copy_file with none/skip/overwrite/update-existing policies;
* current_path getter/setter, absolute and temp_directory_path;
* directory_entry, single-pass directory_iterator and is_empty.

On Linux64 these call the x86-64 syscall ABI directly. On Windows64 they use
wide Win32 APIs and extend long ordinary paths before opening them. Metadata
queries and copies own OS handles with scoped cleanup. The copy loop handles
short reads/writes and checks opened destination identity before truncating;
copying a file onto itself fails without truncating it. A partial copy can
remain after an IO failure. New Linux copies preserve ordinary access bits;
set-id/sticky bits, ACLs, alternate data streams, ownership and timestamps are
not copied by this first subset. Windows permissions reported by status are
derived from readonly/directory attributes, rather than POSIX ACL emulation.
Windows rename follows MoveFileExW replacement behavior; replacing an existing
directory is not provided by that backend.

Missing entries return not_found from status while retaining the native error
in its error_code overload. The throwing status overload returns that value
without throwing. exists(p, ec) clears ec for a known not_found result. Other
operation failures retain an error; file_size/hard_link_count return uintmax_t(-1)
on failure. Throwing operations throw filesystem_error with its code and paths
when exceptions are enabled; the no-exceptions profile calls terminate. There
is no recursive deletion or recursive traversal in this operation set.
Canonical/weakly_canonical and free relative/proximate functions are deferred
until they can actually resolve symbolic links; lexical results are not
presented as those APIs. Link creation, space, permission changes and timestamps
are also outside this initial set.

Directory iteration uses getdents64 on an owned Linux directory descriptor, or
FindFirstFileW/FindNextFileW on an owned Windows search handle. Dot/dot-dot entries
are filtered. Each published directory_entry owns its joined path. Iterator
copies share a single-pass position; incrementing one advances the shared
position, and end/error closes the OS handle immediately. The postfix proxy
owns the previous entry, so `*iterator++` retains that entry. Empty directories
produce end without an error; missing paths and non-directories retain errors.
skip_permission_denied suppresses permission failures while opening the root.
directory_entry refresh records a symlink-status cache; following a cached
symlink still queries the referent, and refresh can replace a stale cache with
not_found. file_size and hard_link_count query the current entry path.

Native ifstream/ofstream/fstream and filebuf accept the owning path directly.
The existing char byte-stream implementation remains the IO backend, with
UTF-8 conversion when passing Windows paths to its own fopen implementation.
Wide file contents and codecvt are not part of filebuf's current subset.

The runtime system error category stores CX errno values. Its default generic
conditions translate to the target's std::errc values explicitly, including on
Windows where numeric POSIX constants can differ. Error categories, error_code,
error_condition, generic/system_category and system_error are native objects.
logic_error/runtime_error and their seven standard derived errors own shared,
immutable message storage: copying/assigning them is noexcept and retains what()
after the original error or source string is destroyed. system_error derives
from runtime_error, as does the existing native format_error. filesystem_error
also shares immutable path storage so copying it is noexcept.

The native compiled sources are sdk/runtime/filesystem.cpp and
sdk/runtime/filesystem_directory.cpp, assigned to cxlibcpp
in its package manifest. Public headers/overlays are installed by the ordinary
runtime header installer. Source fixtures are stdexcept_owned_unit.cpp,
system_error_owned_unit.cpp, filesystem_path_owned_unit.cpp,
filesystem_operations_owned_unit.cpp, filesystem_directory_owned_unit.cpp,
runtime_filesystem_module_unit.cpp and
filesystem_error_guards.cpp under sdk/tests/special, with registrations in
sdk/tests/run.py. Only implementation, documentation and test sources were
written; no build, test execution or other validation was performed.
