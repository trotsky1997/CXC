# Runtime C character classification

The freestanding runtime exports the C ABI functions declared by `<cx/ctype.hpp>`: `isalnum`, `isalpha`, `isblank`, `iscntrl`, `isdigit`, `isgraph`, `islower`, `isprint`, `ispunct`, `isspace`, `isupper`, `isxdigit`, `tolower`, and `toupper`. The C++ header also makes these names available in `std`.

Classification follows the ASCII C locale only. Input is interpreted as `EOF` or an unsigned byte value; values outside that domain are converted to their low unsigned-byte representation. `tolower` and `toupper` preserve `EOF`, map ASCII letters, and return other bytes unchanged. This provides no Unicode, locale database, or locale switching support.

The `<cctype>` overlay uses the host header when `include_next` is supported, then includes the runtime declarations. A toolchain without `include_next` uses the runtime header directly. The parent integration supplies the native source list and installs the overlay.
