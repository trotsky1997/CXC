// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __cplusplus
extern "C" {
#define CX_ROUNDEVEN_NOEXCEPT noexcept
#else
#define CX_ROUNDEVEN_NOEXCEPT
#endif
double roundeven(double value) CX_ROUNDEVEN_NOEXCEPT;
float roundevenf(float value) CX_ROUNDEVEN_NOEXCEPT;
#ifdef __cplusplus
}
#endif
#undef CX_ROUNDEVEN_NOEXCEPT
