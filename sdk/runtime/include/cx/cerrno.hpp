// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/errno.hpp>
#ifdef errno
#undef errno
#endif
#define errno (*cx_errno_location())
#ifdef EPERM
#undef EPERM
#endif
#define EPERM CX_EPERM
#ifdef ENOENT
#undef ENOENT
#endif
#define ENOENT CX_ENOENT
#ifdef ESRCH
#undef ESRCH
#endif
#define ESRCH CX_ESRCH
#ifdef EINTR
#undef EINTR
#endif
#define EINTR CX_EINTR
#ifdef EIO
#undef EIO
#endif
#define EIO CX_EIO
#ifdef ENXIO
#undef ENXIO
#endif
#define ENXIO CX_ENXIO
#ifdef E2BIG
#undef E2BIG
#endif
#define E2BIG CX_E2BIG
#ifdef ENOEXEC
#undef ENOEXEC
#endif
#define ENOEXEC CX_ENOEXEC
#ifdef EBADF
#undef EBADF
#endif
#define EBADF CX_EBADF
#ifdef ECHILD
#undef ECHILD
#endif
#define ECHILD CX_ECHILD
#ifdef EAGAIN
#undef EAGAIN
#endif
#define EAGAIN CX_EAGAIN
#ifdef ENOMEM
#undef ENOMEM
#endif
#define ENOMEM CX_ENOMEM
#ifdef EACCES
#undef EACCES
#endif
#define EACCES CX_EACCES
#ifdef EFAULT
#undef EFAULT
#endif
#define EFAULT CX_EFAULT
#ifdef EBUSY
#undef EBUSY
#endif
#define EBUSY CX_EBUSY
#ifdef EEXIST
#undef EEXIST
#endif
#define EEXIST CX_EEXIST
#ifdef EXDEV
#undef EXDEV
#endif
#define EXDEV CX_EXDEV
#ifdef ENODEV
#undef ENODEV
#endif
#define ENODEV CX_ENODEV
#ifdef ENOTDIR
#undef ENOTDIR
#endif
#define ENOTDIR CX_ENOTDIR
#ifdef EISDIR
#undef EISDIR
#endif
#define EISDIR CX_EISDIR
#ifdef EINVAL
#undef EINVAL
#endif
#define EINVAL CX_EINVAL
#ifdef ENFILE
#undef ENFILE
#endif
#define ENFILE CX_ENFILE
#ifdef EMFILE
#undef EMFILE
#endif
#define EMFILE CX_EMFILE
#ifdef ENOTTY
#undef ENOTTY
#endif
#define ENOTTY CX_ENOTTY
#ifdef EFBIG
#undef EFBIG
#endif
#define EFBIG CX_EFBIG
#ifdef ENOSPC
#undef ENOSPC
#endif
#define ENOSPC CX_ENOSPC
#ifdef ESPIPE
#undef ESPIPE
#endif
#define ESPIPE CX_ESPIPE
#ifdef EROFS
#undef EROFS
#endif
#define EROFS CX_EROFS
#ifdef EMLINK
#undef EMLINK
#endif
#define EMLINK CX_EMLINK
#ifdef EPIPE
#undef EPIPE
#endif
#define EPIPE CX_EPIPE
#ifdef EDOM
#undef EDOM
#endif
#define EDOM CX_EDOM
#ifdef ERANGE
#undef ERANGE
#endif
#define ERANGE CX_ERANGE
#ifdef EDEADLK
#undef EDEADLK
#endif
#define EDEADLK CX_EDEADLK
#ifdef ENAMETOOLONG
#undef ENAMETOOLONG
#endif
#define ENAMETOOLONG CX_ENAMETOOLONG
#ifdef ENOLCK
#undef ENOLCK
#endif
#define ENOLCK CX_ENOLCK
#ifdef ENOSYS
#undef ENOSYS
#endif
#define ENOSYS CX_ENOSYS
#ifdef ENOTEMPTY
#undef ENOTEMPTY
#endif
#define ENOTEMPTY CX_ENOTEMPTY
#ifdef ELOOP
#undef ELOOP
#endif
#define ELOOP CX_ELOOP
#ifdef ENOMSG
#undef ENOMSG
#endif
#define ENOMSG CX_ENOMSG
#ifdef EIDRM
#undef EIDRM
#endif
#define EIDRM CX_EIDRM
#ifdef EOVERFLOW
#undef EOVERFLOW
#endif
#define EOVERFLOW CX_EOVERFLOW
#ifdef EILSEQ
#undef EILSEQ
#endif
#define EILSEQ CX_EILSEQ
#ifdef ECANCELED
#undef ECANCELED
#endif
#define ECANCELED CX_ECANCELED
