// SPDX-License-Identifier: Apache-2.0
// Local synchronous stack capture for the CXC x86-64 standalone runtime.
// Frames contain return addresses, starting at the immediate caller.
// This is a diagnostic walk. It neither runs cleanups nor transfers control.
using word = __UINTPTR_TYPE__;
using usize = __SIZE_TYPE__;

#if defined(_WIN64)
extern "C" __declspec(dllimport) unsigned short __stdcall
RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);
extern "C" [[gnu::noinline]] usize cxcunwind_capture(void** output, usize size, usize skip) noexcept
{
	if (!output || !size || skip >= 65535)
		return 0;
	const auto count = static_cast<unsigned long>(size > 65535 ? 65535 : size);
	return RtlCaptureStackBackTrace(static_cast<unsigned long>(skip + 1), count, output, nullptr);
}
#elif defined(__linux__) && defined(__x86_64__)
#error "Legacy Linux standalone frame-table unwinder retired; Native Course EH is the selected runtime"

#else
#error No local unwind tables for this target
#endif
