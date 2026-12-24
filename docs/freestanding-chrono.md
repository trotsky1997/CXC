# Standalone chrono clocks and absolute waits

The standalone profile supplies the actual bundled `std::chrono::system_clock`
and `std::chrono::steady_clock` public clock calls. The existing duration,
time-point, clock type declarations, and `_V2` inline ABI namespace remain in the
GCC 17 standard header. `high_resolution_clock` keeps the bundled alias to
`system_clock`.

The runtime path is:

```
<chrono> / import std
  system_clock::now() / steady_clock::now()
  cxcrt_chrono_system_count() / cxcrt_chrono_steady_count()
  cxcrt_chrono_system_read() / cxcrt_chrono_steady_read()
  cxcrt_realtime_ns() / cxcrt_monotonic_ns()
  existing narrow OS clock service
```

`sdk/runtime/chrono.cpp` belongs to `cxlibcpp`. It has no dependency on a hosted
standard-library clock or standard header and never calls a same-named hosted
`std::chrono` implementation. The raw clock services remain owned by `cxcrt`.

## Assembly boundary

`sdk/chrono_headers.py` exposes `install_clock_header(prefix)` for a **new SDK
assembly prefix**. After the real bundled headers have been supplied, it adds the
standalone clock bodies to that prefix's `include/c++/17.0.0/bits/chrono.h`.
It preserves the original header's attribution, types, namespace, and hosted
branch. It also supplies the `__CX_FREESTANDING_CHRONO` capability marker.

The source adaptation replaces the two freestanding deleted `now()` members
and the freestanding `from_time_t(long long)` conversion. It does not change
`_GLIBCXX_HOSTED`, introduce replacement clock classes, or modify an old SDK.
An unsupported header layout produces a specific assembly error. A runtime-only
prefix with no bundled standard header returns `installed: false` with reason
`standard_header_missing`; that prefix does not yet provide public chrono clocks.

The runtime header installation supplies `cx/chrono_clock.hpp`, `cx/chrono.hpp`,
and the `libstdcxx/cxlib/chrono` overlay. The `std` module exports the actual
clock types, `time_point`, `time_point_cast`, `sys_time`, and `sys_seconds`, in
addition to its duration support.

## Counts and errors

The bridge uses signed 64-bit nanoseconds, matching the bundled clock durations.
`system_clock` reads Unix-epoch nanoseconds; `steady_clock` reads the monotonic
service used for elapsed time. An unavailable raw service or a value above the
signed duration's maximum is reported instead of wrapping a count.

The following checked calls in `<cx/chrono.hpp>` return `cx::rt::clock_status`
and preserve the output time point on failure:

- `try_system_clock_now(system_clock::time_point&)`
- `try_steady_clock_now(steady_clock::time_point&)`
- `try_system_clock_from_seconds(long long, system_clock::time_point&)`

The status distinguishes success, unavailable service, out-of-range value, and
invalid output pointer at the narrow ABI. The public `now()` functions are
`noexcept` and have no error result. They trap if a valid clock value cannot be
produced. The standard `from_time_t(long long)` conversion likewise traps on an
unrepresentable nanosecond result; the checked conversion supports recoverable
handling. Valid negative whole seconds are supported. The bundled `to_time_t`
continues to truncate fractional seconds toward zero.

## Actual timeout consumers

`condition_variable::wait_until` and `condition_variable_any::wait_until`, with
and without a predicate, convert the caller's absolute deadline to the existing
monotonic `timed_wait32` service. Same-period integral epoch differences are
computed before narrowing, so extreme time points cannot overflow a signed
subtraction. Other duration representations use a wide relative conversion.
The existing nanosecond rounding and OS wait services remain in use.

Even an expired non-predicate wait releases and reacquires the lock. A wake is
classified against the caller's original clock after relocking. Predicate
waits reuse the absolute deadline across notifications and perform the final
predicate check after a timeout. This connects the Core `EventLoop` path that
already waits on `steady_clock` deadlines with `wait_until(predicate)`.

This scope does not provide timezone databases, civil-time parsing, leap-second
services, floating-point environment semantics, or every other chrono facility.
The wider SDK's standard-header and module assembly remains a separate step;
writing this source does not establish that an SDK has been assembled or built.

## Test sources

The following sources have been written and have **not been compiled or run**:

| Source in `sdk/tests/special` | Consumer and setup |
| --- | --- |
| `chrono_unit.cpp` | Actual public clocks and checked bridge, linked with the real `runtime/chrono.cpp` and deterministic raw clock fixture functions. Do not add `runtime/clocks.cpp` to this fixture link. Covers signed range, errors preserving output, zero, negative conversion, and conversion overflow. |
| `chrono_module_unit.cpp` | Actual `import std` clock calls, time-point aliases, and conversions using the assembled SDK's real OS services. |
| `chrono_guard.cpp` | Expected-trap source linked like `chrono_unit.cpp`. Modes `s` and `m`: unavailable system/steady clock; `r`: raw system count out of signed range; `p` and `n`: positive/negative `from_time_t` overflow. Each recognized mode must terminate abnormally; missing or invalid mode returns normally. |
| `chrono_wait_until.cpp` | Header form and optional `AS_MODULE` form. A controlled lock and clock cover spurious wakes, timeout status, predicate priority, lock ownership, and extreme/mixed-duration deadlines; actual public clocks cover expired standard waits. |
| `chrono_core_loop.cpp` | Real Core EventLoop consumer. Add the CX source tree's `support` directory to the include path and use a newly assembled standalone SDK. Covers due timer order, a future timer through absolute waiting, immediate relative scheduling, and cancellation of a clamped distant timer. |

These are correctness cases. They do not collect timing baselines or impose a
performance latency threshold. No test runner, SDK assembly, build, symbol
inspection, or hash operation was executed for this change.
