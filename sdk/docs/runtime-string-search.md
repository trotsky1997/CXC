# Runtime string search and tokenization

The freestanding runtime provides narrow `strstr`, `strspn`, `strcspn`, `strpbrk`, and reentrant `strtok_r`, plus wide `wcsstr`, `wcsspn`, `wcscspn`, `wcspbrk`, and `wcstok`. Wide comparisons `wcscmp` and `wcsncmp` are also provided here.

Search and span operations compare code units and stop at the terminating NUL. An empty substring is found at the start of the input. Empty accept sets produce a zero accepted span and no `strpbrk`/`wcspbrk` match; empty reject sets produce a span through the input terminator. Tokenizers skip leading delimiters, replace a delimiter ending a token with NUL, and return the remaining token through the terminator. Subsequent calls pass a null input and the caller-owned state pointer. Separate state pointers can be used independently; no global tokenizer state is used.

These functions do not perform locale-sensitive matching or Unicode normalization. Wide operations use the target's `wchar_t` code units.