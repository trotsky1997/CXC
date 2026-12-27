// SPDX-License-Identifier: Apache-2.0
union Choice { int value; double other; };
static_assert(__is_constructible(Choice,int));
