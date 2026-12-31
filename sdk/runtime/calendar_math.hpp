// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "include/cx/calendar.hpp"
#include "include/cx/calendar_civil.hpp"

namespace cxc_native_calendar
{
static bool from_unix(long long seconds, cx::calendar::fields* out) noexcept
{
    return from_unix_fields(seconds,out);
}
}
