#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Install the standalone clock bodies into a newly assembled GCC 17 header.

The bundled duration/time_point/clock declarations, inline ABI namespace and
GNU attribution stay in the original header. Hosted declarations are not
changed. This supplies the runtime capability that its freestanding clock
members previously deleted; it does not switch the library to a hosted mode.
"""
from pathlib import Path

_CAPABILITY = "#define __CX_FREESTANDING_CHRONO 1"
_INCLUDE = """#if !_GLIBCXX_HOSTED
# include <cx/chrono_clock.hpp>
#define __CX_FREESTANDING_CHRONO 1
#endif

"""


def _clock_body(source, clock, function):
    start = source.find("struct " + clock)
    if start < 0:
        raise ValueError("bundled chrono has no " + clock + " declaration")
    end = source.find("\n    };", start)
    if end < 0:
        raise ValueError("unsupported bundled chrono clock declaration")
    section = source[start:end]
    deleted = "static time_point now() = delete;"
    if section.count(deleted) != 1:
        raise ValueError("unsupported freestanding " + clock + " declaration")
    body = ("static time_point now() noexcept\n"
            "      { return time_point(duration(::" + function + "())); }")
    return source[:start] + section.replace(deleted, body, 1) + source[end:]


def adapt_clock_header(source):
    """Return the supported source-header adaptation; perform no tool calls."""
    if _CAPABILITY in source:
        if ("::cxcrt_chrono_system_count()" not in source or
                "::cxcrt_chrono_steady_count()" not in source or
                "::cxcrt_chrono_from_seconds(" not in source):
            raise ValueError("incomplete standalone chrono header adaptation")
        return source
    anchor = "namespace std _GLIBCXX_VISIBILITY(default)"
    if source.count(anchor) != 1:
        raise ValueError("unsupported bundled chrono namespace declaration")
    result = _clock_body(source, "system_clock", "cxcrt_chrono_system_count")
    result = _clock_body(result, "steady_clock", "cxcrt_chrono_steady_count")
    signature = "from_time_t(long long __t) noexcept"
    start = result.find(signature)
    if start < 0 or result.find(signature, start + len(signature)) >= 0:
        raise ValueError("unsupported freestanding system_clock conversion")
    opening = result.find("{", start)
    closing = result.find("}", opening)
    if opening < 0 or closing < 0:
        raise ValueError("incomplete freestanding system_clock conversion")
    conversion = """{
        long long __count;
        if (::cxcrt_chrono_from_seconds(__t, &__count) != ::CxChronoStatus::success)
          __builtin_trap();
        return time_point(duration(__count));
      }"""
    result = result[:opening] + conversion + result[closing + 1:]
    return result.replace(anchor, _INCLUDE + anchor, 1)


def install_clock_header(prefix):
    """Adapt only a caller-selected new SDK prefix that already has GCC headers.

    A runtime-only prefix has no standard header yet and reports the remaining
    boundary. The full SDK assembly must invoke this after supplying its headers.
    """
    prefix = Path(prefix).resolve()
    header = prefix / "include/c++/17.0.0/bits/chrono.h"
    if not header.exists():
        return {"installed": False, "reason": "standard_header_missing",
                "header": str(header)}
    if header.is_symlink() or not header.is_file() or not header.resolve().is_relative_to(prefix):
        raise ValueError("chrono header must be an ordinary file inside the SDK prefix")
    original = header.read_text(encoding="utf-8")
    adapted = adapt_clock_header(original)
    if adapted != original:
        staged = header.with_name(header.name + ".cx-chrono.new")
        if staged.exists() or staged.is_symlink():
            raise ValueError("chrono header staging file already exists")
        try:
            staged.write_text(adapted, encoding="utf-8", newline="\n")
            staged.replace(header)
        finally:
            if staged.exists():
                staged.unlink()
    return {"installed": True, "changed": adapted != original,
            "header": str(header), "clocks": ["system_clock", "steady_clock"]}
