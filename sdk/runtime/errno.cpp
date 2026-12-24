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
	case 125: return CX_ECANCELED;
	default: return CX_EIO;
	}
}

extern "C" int* cxcrt_errno_location() noexcept { return cx_errno_location(); }
