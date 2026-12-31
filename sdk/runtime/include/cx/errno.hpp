// SPDX-License-Identifier: Apache-2.0
#pragma once

// cxlib errno values are an independent namespace. They are not OS error codes.
enum cx_errno_value : int {
	CX_EPERM = 1,
	CX_ENOENT = 2,
	CX_ESRCH = 3,
	CX_EINTR = 4,
	CX_EIO = 5,
	CX_ENXIO = 6,
	CX_E2BIG = 7,
	CX_ENOEXEC = 8,
	CX_EBADF = 9,
	CX_ECHILD = 10,
	CX_EAGAIN = 11,
	CX_ENOMEM = 12,
	CX_EACCES = 13,
	CX_EFAULT = 14,
	CX_EBUSY = 16,
	CX_EEXIST = 17,
	CX_EXDEV = 18,
	CX_ENODEV = 19,
	CX_ENOTDIR = 20,
	CX_EISDIR = 21,
	CX_EINVAL = 22,
	CX_ENFILE = 23,
	CX_EMFILE = 24,
	CX_ENOTTY = 25,
	CX_EFBIG = 27,
	CX_ENOSPC = 28,
	CX_ESPIPE = 29,
	CX_EROFS = 30,
	CX_EMLINK = 31,
	CX_EPIPE = 32,
	CX_EDOM = 33,
	CX_ERANGE = 34,
	CX_EDEADLK = 35,
	CX_ENAMETOOLONG = 36,
	CX_ENOLCK = 37,
	CX_ENOSYS = 38,
	CX_ENOTEMPTY = 39,
	CX_ELOOP = 40,
	CX_ENOMSG = 42,
	CX_EIDRM = 43,
	CX_EOVERFLOW = 75,
	CX_EILSEQ = 84,
	CX_EPROTO = 71,
	CX_ENOTSOCK = 88,
	CX_EDESTADDRREQ = 89,
	CX_EMSGSIZE = 90,
	CX_EPROTOTYPE = 91,
	CX_ENOPROTOOPT = 92,
	CX_EPROTONOSUPPORT = 93,
	CX_ESOCKTNOSUPPORT = 94,
	CX_EOPNOTSUPP = 95,
	CX_EPFNOSUPPORT = 96,
	CX_EAFNOSUPPORT = 97,
	CX_EADDRINUSE = 98,
	CX_EADDRNOTAVAIL = 99,
	CX_ENETDOWN = 100,
	CX_ENETUNREACH = 101,
	CX_ENETRESET = 102,
	CX_ECONNABORTED = 103,
	CX_ECONNRESET = 104,
	CX_ENOBUFS = 105,
	CX_EISCONN = 106,
	CX_ENOTCONN = 107,
	CX_ESHUTDOWN = 108,
	CX_ETOOMANYREFS = 109,
	CX_ETIMEDOUT = 110,
	CX_ECONNREFUSED = 111,
	CX_EHOSTDOWN = 112,
	CX_EHOSTUNREACH = 113,
	CX_EALREADY = 114,
	CX_EINPROGRESS = 115,
	CX_ECANCELED = 125
};

#ifdef __cplusplus
extern "C" {
#endif

// Returns the calling thread's writable cxlib error slot.
int* cx_errno_location(void) noexcept;

// Convert a positive Linux x86-64 errno number to the cxlib namespace.
// Unknown OS values map to CX_EIO; non-positive values are not errors and map to 0.
int cx_errno_from_os(long os_error) noexcept;

#ifdef __cplusplus
}
#endif
