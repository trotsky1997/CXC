// SPDX-License-Identifier: Apache-2.0
#include "include/cx/errno.hpp"

namespace {
thread_local int cx_thread_errno = 0;
}

extern "C" int* cx_errno_location(void) noexcept
{
	return &cx_thread_errno;
}

extern "C" int cx_errno_from_os(long os_error) noexcept
{
	if (os_error <= 0)
		return 0;

	// Linux x86-64 errno numbers used by the runtime's raw syscall boundary.
	// Keep this list explicit: OS values never become cxlib errno values directly.
	switch (os_error) {
	case 1: return CX_EPERM;
	case 2: return CX_ENOENT;
	case 3: return CX_ESRCH;
	case 4: return CX_EINTR;
	case 5: return CX_EIO;
	case 6: return CX_ENXIO;
	case 7: return CX_E2BIG;
	case 8: return CX_ENOEXEC;
	case 9: return CX_EBADF;
	case 10: return CX_ECHILD;
	case 11: return CX_EAGAIN;
	case 12: return CX_ENOMEM;
	case 13: return CX_EACCES;
	case 14: return CX_EFAULT;
	case 16: return CX_EBUSY;
	case 17: return CX_EEXIST;
	case 18: return CX_EXDEV;
	case 19: return CX_ENODEV;
	case 20: return CX_ENOTDIR;
	case 21: return CX_EISDIR;
	case 22: return CX_EINVAL;
	case 23: return CX_ENFILE;
	case 24: return CX_EMFILE;
	case 25: return CX_ENOTTY;
	case 27: return CX_EFBIG;
	case 28: return CX_ENOSPC;
	case 29: return CX_ESPIPE;
	case 30: return CX_EROFS;
	case 31: return CX_EMLINK;
	case 32: return CX_EPIPE;
	case 33: return CX_EDOM;
	case 34: return CX_ERANGE;
	case 35: return CX_EDEADLK;
	case 36: return CX_ENAMETOOLONG;
	case 37: return CX_ENOLCK;
	case 38: return CX_ENOSYS;
	case 39: return CX_ENOTEMPTY;
	case 40: return CX_ELOOP;
	case 42: return CX_ENOMSG;
	case 43: return CX_EIDRM;
	case 75: return CX_EOVERFLOW;
	case 84: return CX_EILSEQ;
	case 71: return CX_EPROTO;
	case 88: return CX_ENOTSOCK;
	case 89: return CX_EDESTADDRREQ;
	case 90: return CX_EMSGSIZE;
	case 91: return CX_EPROTOTYPE;
	case 92: return CX_ENOPROTOOPT;
	case 93: return CX_EPROTONOSUPPORT;
	case 94: return CX_ESOCKTNOSUPPORT;
	case 95: return CX_EOPNOTSUPP;
	case 96: return CX_EPFNOSUPPORT;
	case 97: return CX_EAFNOSUPPORT;
	case 98: return CX_EADDRINUSE;
	case 99: return CX_EADDRNOTAVAIL;
	case 100: return CX_ENETDOWN;
	case 101: return CX_ENETUNREACH;
	case 102: return CX_ENETRESET;
	case 103: return CX_ECONNABORTED;
	case 104: return CX_ECONNRESET;
	case 105: return CX_ENOBUFS;
	case 106: return CX_EISCONN;
	case 107: return CX_ENOTCONN;
	case 108: return CX_ESHUTDOWN;
	case 109: return CX_ETOOMANYREFS;
	case 110: return CX_ETIMEDOUT;
	case 111: return CX_ECONNREFUSED;
	case 112: return CX_EHOSTDOWN;
	case 113: return CX_EHOSTUNREACH;
	case 114: return CX_EALREADY;
	case 115: return CX_EINPROGRESS;
	case 125: return CX_ECANCELED;
	default: return CX_EIO;
	}
}

extern "C" int* cxcrt_errno_location() noexcept { return cx_errno_location(); }
