// SPDX-License-Identifier: Apache-2.0
extern "C" const char* object_listing_literal() noexcept { return "A\0\377"; }
extern "C" int object_listing_answer() noexcept { return 42; }
