// SPDX-License-Identifier: Apache-2.0
// Unbuffered standalone FILE streams for Linux64 and Windows64.
#include "include/cx/stdio.hpp"
#include "include/cx/stdio_position.hpp"
#include "include/cx/stdio_temporary.hpp"
#include "include/cx/wchar.hpp"
#include "include/cx/errno.hpp"

using usize = __SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
extern "C" void cxcrt_wait32(const unsigned*, unsigned) noexcept;
extern "C" void cxcrt_wake32(const unsigned*, bool) noexcept;
extern "C" int* cx_errno_location() noexcept;

#if defined(_WIN64)
extern "C"
{
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t*, unsigned long, unsigned long,
                                               void*, unsigned long, unsigned long, void*);
__declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned, unsigned long, const char*,
                                                     int, wchar_t*, int);
__declspec(dllimport) unsigned long __stdcall GetFullPathNameW(const wchar_t*, unsigned long,
                                                            wchar_t*, wchar_t**);
__declspec(dllimport) int __stdcall ReadFile(void*, void*, unsigned long, unsigned long*, void*);
__declspec(dllimport) int __stdcall WriteFile(void*, const void*, unsigned long, unsigned long*, void*);
__declspec(dllimport) int __stdcall SetFilePointerEx(void*, long long, long long*, unsigned long);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) void* __stdcall GetStdHandle(unsigned long);
__declspec(dllimport) unsigned long __stdcall GetLastError();
}
#elif defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
#else
#error No standalone FILE implementation for this target
#endif

struct cx_FILE
{
    usize handle;
    unsigned flags;
    unsigned lock;
    int orientation=0;
    mbstate_t conversion{};
    wint_t wide_pushback=0;
    unsigned wide_pushback_bytes=0;
};

namespace
{
constexpr unsigned readable = 1, writable = 2, allocated = 4, closed = 8;
constexpr unsigned eof_bit = 16, error_bit = 32, pushback_bit = 64;
// The byte is meaningful only while pushback_bit is set. Keeping it in flags
// preserves the stream allocation layout and its existing ownership model.
constexpr unsigned pushback_shift = 8, pushback_mask = 255u << pushback_shift;
constexpr usize invalid_handle = ~usize(0);
FILE standard_in{invalid_handle, readable, 0};
FILE standard_out{invalid_handle, writable, 0};
FILE standard_err{invalid_handle, writable, 0};
unsigned standard_state;

void error_number(int value) noexcept { *cx_errno_location() = value; }
void file_error(FILE* file, int value) noexcept
{
    if (file) file->flags |= error_bit;
    error_number(value);
}
bool has_pushback(const FILE* file) noexcept { return (file->flags & pushback_bit) != 0; }
unsigned char take_pushback(FILE* file) noexcept
{
    const auto value = static_cast<unsigned char>(file->flags >> pushback_shift);
    file->flags &= ~(pushback_bit | pushback_mask);
    return value;
}

#ifdef _WIN64
int windows_error(unsigned long value) noexcept
{
    switch (value)
    {
    case 2: case 3: return 2;                 // ENOENT
    case 4: return 24;                       // EMFILE
    case 5: case 32: case 33: return 13;      // EACCES
    case 6: return 9;                        // EBADF
    case 8: case 14: return 12;              // ENOMEM
    case 19: return 30;                     // EROFS
    case 80: case 183: return 17;            // EEXIST
    case 87: return 22;                     // EINVAL
    case 109: case 232: return 32;           // EPIPE
    case 112: return 28;                     // ENOSPC
    case 206: return 36;                     // ENAMETOOLONG
    default: return 5;                      // EIO
    }
}

wchar_t* wide_path(const char* source) noexcept
{
    const int count = MultiByteToWideChar(65001, 8, source, -1, nullptr, 0);
    if (count <= 0) { error_number(84); return nullptr; } // EILSEQ
    if (count > 32767) { error_number(36); return nullptr; }
    auto* wide = static_cast<wchar_t*>(cxcrt_allocate(usize(count) * sizeof(wchar_t), alignof(wchar_t)));
    if (!wide) { error_number(12); return nullptr; }
    if (MultiByteToWideChar(65001, 8, source, -1, wide, count) != count)
    {
        cxcrt_deallocate(wide);
        error_number(84);
        return nullptr;
    }
    // Existing extended/device paths retain their explicit Win32 spelling.
    if (count < 248 || (count >= 5 && wide[0] == '\\' && wide[1] == '\\' &&
                       (wide[2] == '?' || wide[2] == '.') && wide[3] == '\\'))
        return wide;
    const unsigned long needed = GetFullPathNameW(wide, 0, nullptr, nullptr);
    if (!needed || needed > 32759)
    {
        const auto code = needed ? 36 : windows_error(GetLastError());
        cxcrt_deallocate(wide); error_number(code); return nullptr;
    }
    auto* full = static_cast<wchar_t*>(cxcrt_allocate(usize(needed) * sizeof(wchar_t), alignof(wchar_t)));
    if (!full) { cxcrt_deallocate(wide); error_number(12); return nullptr; }
    const auto length = GetFullPathNameW(wide, needed, full, nullptr);
    cxcrt_deallocate(wide);
    if (!length || length >= needed)
    {
        cxcrt_deallocate(full); error_number(36); return nullptr;
    }
    const bool unc = length >= 2 && full[0] == '\\' && full[1] == '\\';
    const usize prefix = unc ? 8 : 4, skip = unc ? 2 : 0;
    auto* extended = static_cast<wchar_t*>(cxcrt_allocate((prefix + length - skip + 1) * sizeof(wchar_t), alignof(wchar_t)));
    if (!extended) { cxcrt_deallocate(full); error_number(12); return nullptr; }
    const wchar_t* marker = unc ? L"\\\\?\\UNC\\" : L"\\\\?\\";
    for (usize i = 0; i < prefix; ++i) extended[i] = marker[i];
    for (usize i = skip; i <= length; ++i)
        extended[prefix + i - skip] = full[i] == '/' ? L'\\' : full[i];
    cxcrt_deallocate(full);
    return extended;
}
#endif

class FileLock
{
    FILE* file_;
public:
    explicit FileLock(FILE* file) noexcept : file_(file)
    {
        if (!file_) return;
        while (__atomic_exchange_n(&file_->lock, 1u, __ATOMIC_ACQUIRE))
            cxcrt_wait32(&file_->lock, 1);
    }
    void release() noexcept
    {
        if (!file_) return;
        __atomic_store_n(&file_->lock, 0u, __ATOMIC_RELEASE);
        cxcrt_wake32(&file_->lock, true);
        file_ = nullptr;
    }
    ~FileLock() { release(); }
};

bool usable(FILE* file, unsigned access) noexcept
{
    if (!file || file->handle == invalid_handle || (file->flags & closed) ||
        (access && !(file->flags & access)))
    {
        file_error(file, 9);
        return false;
    }
    return true;
}

bool byte_orientation(FILE* file) noexcept {
    if(file->orientation>0) {file_error(file,22);return false;}
    if(!file->orientation)file->orientation=-1;
    return true;
}

long transfer(FILE* file, void* data, usize count, bool writing) noexcept
{
    const usize chunk = count > 0x7ffff000 ? 0x7ffff000 : count;
#ifdef _WIN64
    unsigned long done = 0;
    const bool ok = writing
        ? WriteFile(reinterpret_cast<void*>(file->handle), data, static_cast<unsigned long>(chunk), &done, nullptr) != 0
        : ReadFile(reinterpret_cast<void*>(file->handle), data, static_cast<unsigned long>(chunk), &done, nullptr) != 0;
    if (!ok)
    {
        const unsigned long code = GetLastError();
        if (!writing && code == 234 && done) return static_cast<long>(done); // message-pipe fragment
        if (!writing && (code == 38 || code == 109 || code == 232)) return 0;
        file_error(file, windows_error(code));
        return -1;
    }
    return static_cast<long>(done);
#else
    const long result = kernel(writing ? 1 : 0, static_cast<long>(file->handle),
                               reinterpret_cast<long>(data), static_cast<long>(chunk));
    if (result == -4) return -2;
    if (result < 0) { file_error(file, static_cast<int>(-result)); return -1; }
    return result;
#endif
}

long long position(FILE* file, long long offset, int origin) noexcept
{
#ifdef _WIN64
    long long result = 0;
    if (!SetFilePointerEx(reinterpret_cast<void*>(file->handle), offset, &result, static_cast<unsigned long>(origin)))
    {
        file_error(file, windows_error(GetLastError()));
        return -1;
    }
    return result;
#else
    const long result = kernel(8, static_cast<long>(file->handle), offset, origin);
    if (result < 0) file_error(file, static_cast<int>(-result));
    return result < 0 ? -1 : result;
#endif
}

// Restore the logical position before writing over a pending pushed-back byte.
// On failure the byte remains available to the reader.
bool prepare_write(FILE* file) noexcept
{
    if (!has_pushback(file)) return true;
    if (position(file, -1, SEEK_CUR) < 0) return false;
    (void)take_pushback(file);
    return true;
}

usize write_bytes(FILE* file, const unsigned char* data, usize count) noexcept
{
    usize done = 0;
    while (done < count)
    {
        const long result = transfer(file, const_cast<unsigned char*>(data + done), count - done, true);
        if (result == -2) continue;
        if (result <= 0)
        {
            if (!result) file_error(file, 5);
            break;
        }
        done += static_cast<usize>(result);
    }
    return done;
}
}

extern "C" bool cx_stdio_init() noexcept
{
    unsigned state = __atomic_load_n(&standard_state, __ATOMIC_ACQUIRE);
    if (state != 2)
    {
        unsigned expected = 0;
        if (__atomic_compare_exchange_n(&standard_state, &expected, 1u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        {
#ifdef _WIN64
            standard_in.handle = reinterpret_cast<usize>(GetStdHandle(static_cast<unsigned long>(-10)));
            standard_out.handle = reinterpret_cast<usize>(GetStdHandle(static_cast<unsigned long>(-11)));
            standard_err.handle = reinterpret_cast<usize>(GetStdHandle(static_cast<unsigned long>(-12)));
            if (!standard_in.handle) standard_in.handle = invalid_handle;
            if (!standard_out.handle) standard_out.handle = invalid_handle;
            if (!standard_err.handle) standard_err.handle = invalid_handle;
#else
            standard_in.handle = 0; standard_out.handle = 1; standard_err.handle = 2;
#endif
            __atomic_store_n(&standard_state, 2u, __ATOMIC_RELEASE);
            cxcrt_wake32(&standard_state, true);
        }
        else
            while (__atomic_load_n(&standard_state, __ATOMIC_ACQUIRE) != 2)
                cxcrt_wait32(&standard_state, 1);
    }
    return standard_in.handle != invalid_handle && standard_out.handle != invalid_handle &&
           standard_err.handle != invalid_handle;
}

extern "C" FILE* cx_stdio_stdin() noexcept { (void)cx_stdio_init(); return &standard_in; }
extern "C" FILE* cx_stdio_stdout() noexcept { (void)cx_stdio_init(); return &standard_out; }
extern "C" FILE* cx_stdio_stderr() noexcept { (void)cx_stdio_init(); return &standard_err; }

extern "C" FILE* cx_stdio_adopt_native(__UINTPTR_TYPE__ handle,unsigned access) noexcept
{
    if(!access || (access&~(readable|writable))) {error_number(22);return nullptr;}
    if(handle==invalid_handle
#ifdef _WIN64
       || !handle
#else
       || handle>0x7fffffffUL
#endif
    ) {error_number(9);return nullptr;}
    auto* file=static_cast<FILE*>(cxcrt_allocate(sizeof(FILE),alignof(FILE)));
    if(!file) {error_number(12);return nullptr;}
    *file={handle,access|allocated,0};
    return file;
}

#if defined(__linux__) && defined(__x86_64__)
namespace {
long descriptor_status(int fd,int command,long value=0) noexcept
{
    for(unsigned attempt=0;attempt<8;++attempt) {
        const long result=kernel(72,fd,command,value);
        if(result!=-4)return result;
    }
    return -4;
}
}

extern "C" FILE* fdopen(int fd,const char* mode)
{
    if(!mode || !*mode) {error_number(CX_EINVAL);return nullptr;}
    const bool append=mode[0]=='a';
    if(mode[0]!='r' && mode[0]!='w' && !append) {
        error_number(CX_EINVAL);return nullptr;
    }
    bool update=false,binary=false;
    for(unsigned i=1;mode[i];++i) {
        if(mode[i]=='+'&&!update)update=true;
        else if(mode[i]=='b'&&!binary)binary=true;
        else {error_number(CX_EINVAL);return nullptr;}
    }
    const unsigned access=update?readable|writable:mode[0]=='r'?readable:writable;
    // Check actual open-file access before creating a stream. O_PATH is not
    // readable merely because its O_ACCMODE bits happen to be zero.
    const long current=descriptor_status(fd,3); // F_GETFL
    if(current<0) {error_number(cx_errno_from_os(-current));return nullptr;}
    constexpr long append_flag=02000,path_flag=010000000;
    const long access_mode=current&3;
    if((current&path_flag) || access_mode==3) {
        error_number(CX_EBADF);return nullptr;
    }
    if(((access&readable)&&access_mode==1) || ((access&writable)&&access_mode==0)) {
        error_number(CX_EINVAL);return nullptr;
    }
    // Allocate first, so allocation failure cannot mutate the open file
    // description. On any failed flag update, release only the new stream
    // storage: the caller still owns the untouched raw descriptor.
    FILE* file=cx_stdio_adopt_native(static_cast<usize>(fd),access);
    if(!file)return nullptr;
    if(append && !(current&append_flag)) {
        const long status=descriptor_status(fd,4,current|append_flag); // F_SETFL
        if(status<0) {
            cxcrt_deallocate(file);
            error_number(cx_errno_from_os(-status));return nullptr;
        }
    }
    // No open/truncate/seek/dup operation: preserve descriptor position and
    // make append writes atomic through the actual kernel status flag.
    return file;
}

extern "C" int fileno(FILE* file)
{
    FileLock lock(file);
    if(!usable(file,0))return -1;
    if(file->handle>0x7fffffffUL) {
        file_error(file,CX_EBADF);return -1;
    }
    return static_cast<int>(file->handle);
}
#endif

extern "C" FILE* fopen(const char* name, const char* mode)
{
    if (!name || !mode || !*name || !*mode) { error_number(22); return nullptr; }
    const bool append = mode[0] == 'a', truncate = mode[0] == 'w';
    if (!append && !truncate && mode[0] != 'r') { error_number(22); return nullptr; }
    bool update = false, exclusive = false, text_marker = false;
    for (usize i = 1; mode[i]; ++i)
    {
        if (mode[i] == '+' && !update) update = true;
        else if ((mode[i] == 'b' || mode[i] == 't') && !text_marker) text_marker = true;
        else if (mode[i] == 'x' && truncate && !exclusive) exclusive = true;
        else { error_number(22); return nullptr; }
    }
    const unsigned access = update ? readable | writable : mode[0] == 'r' ? readable : writable;
#ifdef _WIN64
    wchar_t* wide = wide_path(name);
    if (!wide) return nullptr;
    const unsigned long permissions = (access & readable ? 0x80000000UL : 0) |
        (access & writable ? append ? 4UL : 0x40000000UL : 0);
    const unsigned long disposition = exclusive ? 1 : truncate ? 2 : append ? 4 : 3;
    void* native = CreateFileW(wide, permissions, 1UL | 2UL | 4UL, nullptr, disposition, 0x80, nullptr);
    const auto code = GetLastError();
    cxcrt_deallocate(wide);
    if (reinterpret_cast<usize>(native) == invalid_handle)
    {
        error_number(windows_error(code)); return nullptr;
    }
    const usize handle = reinterpret_cast<usize>(native);
#else
    const long permissions = update ? 2 : access & writable ? 1 : 0;
    const long flags = permissions | ((truncate || append) ? 64 : 0) |
        (truncate ? 512 : 0) | (exclusive ? 128 : 0) | (append ? 1024 : 0) | 0x80000;
    long native;
    do { native = kernel(257, -100, reinterpret_cast<long>(name), flags, 0666); } while (native == -4);
    if (native < 0) { error_number(static_cast<int>(-native)); return nullptr; }
    const usize handle = static_cast<usize>(native);
#endif
    auto* file = static_cast<FILE*>(cxcrt_allocate(sizeof(FILE), alignof(FILE)));
    if (!file)
    {
#ifdef _WIN64
        CloseHandle(reinterpret_cast<void*>(handle));
#else
        kernel(3, static_cast<long>(handle));
#endif
        error_number(12); return nullptr;
    }
    *file = {handle, access | allocated, 0};
    // a+ starts its read position at the beginning; writes append in the OS.
    // Seeking here is best effort so a writable pipe is still a usable stream.
    if (append && !update)
    {
#ifdef _WIN64
        long long unused;
        (void)SetFilePointerEx(reinterpret_cast<void*>(handle), 0, &unused, 2);
#else
        (void)kernel(8, static_cast<long>(handle), 0, 2);
#endif
    }
    return file;
}

#if defined(__linux__) && defined(__x86_64__)
extern "C" int rename(const char* from, const char* to) noexcept
{
    // A single namespace operation. Never retry an ambiguous mutation.
    const long result = kernel(82, reinterpret_cast<long>(from), reinterpret_cast<long>(to));
    if (result >= 0) return 0;
    error_number(cx_errno_from_os(-result));
    return -1;
}
#endif

extern "C" int fclose(FILE* file)
{
    FileLock lock(file);
    if (!usable(file, 0)) return EOF;
    const bool release_storage = (file->flags & allocated) != 0;
    int result = 0;
#ifdef _WIN64
    if (!CloseHandle(reinterpret_cast<void*>(file->handle)))
    {
        file_error(file, windows_error(GetLastError())); result = EOF;
    }
#else
    const long status = kernel(3, static_cast<long>(file->handle));
    if (status < 0) { file_error(file, static_cast<int>(-status)); result = EOF; }
#endif
    file->handle = invalid_handle;
    file->flags = (file->flags & ~(pushback_bit | pushback_mask)) | closed;
    lock.release();
    if (release_storage) cxcrt_deallocate(file);
    return result;
}

extern "C" int ungetc(int character, FILE* file)
{
    if (character == EOF) return EOF;
    FileLock lock(file);
    if (!usable(file, readable) || !byte_orientation(file)) return EOF;
    if (has_pushback(file)) return EOF;
    const auto value = static_cast<unsigned char>(character);
    file->flags = (file->flags & ~(eof_bit | pushback_mask)) |
                  pushback_bit | (static_cast<unsigned>(value) << pushback_shift);
    return static_cast<int>(value);
}

extern "C" usize fread(void* data, usize size, usize count, FILE* file)
{
    if (!size || !count) return 0;
    FileLock lock(file);
    if (!usable(file, readable) || !byte_orientation(file)) return 0;
    usize total;
    if (!data || __builtin_mul_overflow(size, count, &total) || total > __PTRDIFF_MAX__)
    { file_error(file, 22); return 0; }
    if (file->flags & eof_bit) return 0;
    usize done = 0;
    if (has_pushback(file)) static_cast<unsigned char*>(data)[done++] = take_pushback(file);
    while (done < total)
    {
        const long result = transfer(file, static_cast<unsigned char*>(data) + done, total - done, false);
        if (result == -2) continue;
        if (result < 0) break;
        if (!result) { file->flags |= eof_bit; break; }
        done += static_cast<usize>(result);
    }
    return done / size;
}

extern "C" usize fwrite(const void* data, usize size, usize count, FILE* file)
{
    if (!size || !count) return 0;
    FileLock lock(file);
    if (!usable(file, writable) || !byte_orientation(file)) return 0;
    usize total;
    if (!data || __builtin_mul_overflow(size, count, &total) || total > __PTRDIFF_MAX__)
    { file_error(file, 22); return 0; }
    if (!prepare_write(file)) return 0;
    return write_bytes(file, static_cast<const unsigned char*>(data), total) / size;
}

extern "C" int fflush(FILE* file)
{
    // All writes are synchronous and unbuffered. This is not a durability API.
    if (!file) return 0;
    FileLock lock(file);
    return usable(file, 0) ? 0 : EOF;
}

extern "C" int cx_fseek64(FILE* file, long long offset, int origin)
{
    FileLock lock(file);
    if (!usable(file, 0)) return -1;
    if (origin < 0 || origin > 2) { file_error(file, 22); return -1; }
    if (origin == SEEK_CUR && (has_pushback(file) || file->wide_pushback_bytes))
    {
        const long long adjust=has_pushback(file)?1:file->wide_pushback_bytes;
        if (__builtin_sub_overflow(offset, adjust, &offset)) { file_error(file, 75); return -1; }
    }
    if (position(file, offset, origin) < 0) return -1;
    file->flags &= ~(eof_bit | pushback_bit | pushback_mask);
    file->wide_pushback_bytes=0;
    file->conversion={};
    return 0;
}
extern "C" int fseek(FILE* file, long offset, int origin) { return cx_fseek64(file, offset, origin); }
extern "C" long long cx_ftell64(FILE* file)
{
    FileLock lock(file);
    if (!usable(file, 0)) return -1;
    const long long offset = position(file, 0, SEEK_CUR);
    const long long adjust=has_pushback(file)?1:file->wide_pushback_bytes;
    return offset < 0 ? -1 : offset-adjust;
}
extern "C" long ftell(FILE* file)
{
    const long long offset = cx_ftell64(file);
    if (offset < 0) return -1;
    if (static_cast<unsigned long long>(offset) > __LONG_MAX__)
    {
        FileLock lock(file); file_error(file, 75); return -1;
    }
    return static_cast<long>(offset);
}
extern "C" void rewind(FILE* file) { (void)fseek(file, 0, SEEK_SET); clearerr(file); }
extern "C" int feof(FILE* file)
{
    FileLock lock(file);
    return file && (file->flags & eof_bit) ? 1 : 0;
}
extern "C" int ferror(FILE* file)
{
    FileLock lock(file);
    return file && (file->flags & error_bit) ? 1 : 0;
}
extern "C" void clearerr(FILE* file)
{
    FileLock lock(file);
    if (file) file->flags &= ~(eof_bit | error_bit);
}

// Private bridges let one public text/format operation hold the stream lock.
extern "C" void cx_stdio_set_error(FILE* file, int code) noexcept
{
    FileLock lock(file);
    file_error(file, code);
}
extern "C" int cx_stdio_write_text(FILE* file, const char* text, bool newline) noexcept
{
    FileLock lock(file);
    if (!usable(file, writable)) return EOF;
    if (!text) { file_error(file, 22); return EOF; }
    usize length = 0;
    while (text[length])
    {
        if (length == __PTRDIFF_MAX__) { file_error(file, 75); return EOF; }
        ++length;
    }
    if (length || newline)
        if (!prepare_write(file)) return EOF;
    if (write_bytes(file, reinterpret_cast<const unsigned char*>(text), length) != length) return EOF;
    const unsigned char lf = '\n';
    return newline && write_bytes(file, &lf, 1) != 1 ? EOF : 0;
}

extern "C" char* cx_stdio_read_line(FILE* file, char* text, int capacity) noexcept
{
    FileLock lock(file);
    if (!usable(file, readable)) return nullptr;
    if (!text || capacity <= 0) { file_error(file, 22); return nullptr; }
    if (capacity == 1) { text[0] = 0; return text; }
    if (file->flags & eof_bit) return nullptr;
    int done = 0;
    while (done < capacity - 1)
    {
        unsigned char value;
        if (has_pushback(file)) value = take_pushback(file);
        else
        {
            const long count = transfer(file, &value, 1, false);
            if (count == -2) continue;
            if (count < 0) { text[done] = 0; return nullptr; }
            if (!count)
            {
                file->flags |= eof_bit;
                if (!done) return nullptr;
                break;
            }
        }
        text[done++] = static_cast<char>(value);
        if (value == '\n') break;
    }
    text[done] = 0;
    return text;
}

extern "C" int cx_stdio_capture_position(FILE* file,fpos_t* out) noexcept {
    FileLock lock(file);
    if(!out) {file_error(file,22);return -1;}
    if(!usable(file,0))return -1;
    long long offset=position(file,0,SEEK_CUR);
    if(offset<0)return -1;
    offset-=has_pushback(file)?1:file->wide_pushback_bytes;
    if(offset<0) {file_error(file,22);return -1;}
    *out={offset,file->conversion};
    return 0;
}
extern "C" int cx_stdio_restore_position(FILE* file,const fpos_t* value) noexcept {
    FileLock lock(file);
    if(!value || value->offset<0 || value->conversion.count>3) {file_error(file,22);return -1;}
    if(!usable(file,0) || position(file,value->offset,SEEK_SET)<0)return -1;
    file->flags&=~(eof_bit|pushback_bit|pushback_mask);
    file->wide_pushback_bytes=0;
    file->conversion=value->conversion;
    return 0;
}
extern "C" int fwide(FILE* file,int mode) noexcept {
    FileLock lock(file);
    if(!usable(file,0))return 0;
    if(!file->orientation && mode)file->orientation=mode>0?1:-1;
    return file->orientation;
}
extern "C" wint_t fgetwc(FILE* file) {
    FileLock lock(file);
    if(!usable(file,readable))return WEOF;
    if(file->orientation<0) {file_error(file,22);return WEOF;}
    file->orientation=1;
    if(file->wide_pushback_bytes) {
        auto result=file->wide_pushback;file->wide_pushback_bytes=0;return result;
    }
    if(file->flags&eof_bit)return WEOF;
    for(unsigned step=0;step<4;++step) {
        unsigned char byte=0;
        long read;
        do {read=transfer(file,&byte,1,false);}while(read==-2);
        if(read<=0) {
            if(!read)file->flags|=eof_bit;
            if(!mbsinit(&file->conversion)) {file->conversion={};file_error(file,84);}
            return WEOF;
        }
        wchar_t wc=0;
        auto result=mbrtowc(&wc,reinterpret_cast<const char*>(&byte),1,&file->conversion);
        if(result==usize(-2))continue;
        if(result==usize(-1) || static_cast<wint_t>(wc)==WEOF) {file_error(file,84);return WEOF;}
        return static_cast<wint_t>(wc);
    }
    file->conversion={};file_error(file,84);return WEOF;
}
extern "C" wint_t fputwc(wchar_t wc,FILE* file) {
    FileLock lock(file);
    if(!usable(file,writable))return WEOF;
    if(static_cast<wint_t>(wc)==WEOF) {file_error(file,84);return WEOF;}
    if(file->orientation<0) {file_error(file,22);return WEOF;}
    file->orientation=1;
    if(file->wide_pushback_bytes) {
        if(position(file,-static_cast<long long>(file->wide_pushback_bytes),SEEK_CUR)<0)return WEOF;
        file->wide_pushback_bytes=0;
    }
    char bytes[4];mbstate_t staged=file->conversion;
    auto count=wcrtomb(bytes,wc,&staged);
    if(count==usize(-1)) {file_error(file,84);return WEOF;}
    if(write_bytes(file,reinterpret_cast<const unsigned char*>(bytes),count)!=count)return WEOF;
    file->conversion=staged;
    return static_cast<wint_t>(wc);
}
extern "C" wint_t ungetwc(wint_t wc,FILE* file) {
    if(wc==WEOF)return WEOF;
    FileLock lock(file);
    if(!usable(file,readable) || file->orientation<0 || file->wide_pushback_bytes)return WEOF;
    auto value=static_cast<wchar_t>(wc);
    if(static_cast<wint_t>(value)!=wc) {file_error(file,84);return WEOF;}
    char bytes[4];mbstate_t state{};
    auto count=wcrtomb(bytes,value,&state);
    if(count==usize(-1)) {file_error(file,84);return WEOF;}
    file->orientation=1;file->flags&=~eof_bit;
    file->wide_pushback=wc;file->wide_pushback_bytes=static_cast<unsigned>(count);
    return wc;
}
extern "C" wint_t getwc(FILE* file) {return fgetwc(file);}
extern "C" wint_t getwchar() {return fgetwc(stdin);}
extern "C" wint_t putwc(wchar_t value,FILE* file) {return fputwc(value,file);}
extern "C" wint_t putwchar(wchar_t value) {return fputwc(value,stdout);}
extern "C" wchar_t* fgetws(wchar_t* out,int size,FILE* file) {
    if(!out || size<=0) {*cx_errno_location()=22;return nullptr;}
    if(size==1) {out[0]=0;return out;}
    int count=0;
    while(count<size-1) {
        auto value=fgetwc(file);
        if(value==WEOF) {if(!count || ferror(file))return nullptr;break;}
        out[count++]=static_cast<wchar_t>(value);
        if(value==L'\n')break;
    }
    out[count]=0;return out;
}
extern "C" int fputws(const wchar_t* text,FILE* file) {
    if(!text) {*cx_errno_location()=22;return -1;}
    for(;*text;++text)if(fputwc(*text,file)==WEOF)return -1;
    return 0;
}
