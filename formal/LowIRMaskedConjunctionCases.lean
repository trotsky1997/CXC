-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRMaskedConjunction
open Strict.LowIRMaskedConjunction
-- Compatible overlapping patterns and disjoint patterns.
#guard ((5 : BitVec 8) &&& 7) == 5
#guard ((5 : BitVec 8) &&& 6) == 4
#guard ((5 : BitVec 8) &&& 6) == ((4 : BitVec 8) &&& 7)
#guard decide (((5 : BitVec 8) &&& 7 = 5 ∧ (5 : BitVec 8) &&& 6 = 4) ↔ ((5 : BitVec 8) &&& (7 ||| 6) = (5 ||| 4)))
#guard decide (((6 : BitVec 8) &&& 7 ≠ 5 ∨ (6 : BitVec 8) &&& 6 ≠ 4) ↔ ((6 : BitVec 8) &&& (7 ||| 6) ≠ (5 ||| 4)))
#guard decide (((0xA5 : BitVec 8) &&& 0x0F = 5 ∧ (0xA5 : BitVec 8) &&& 0xF0 = 0xA0) ↔ ((0xA5 : BitVec 8) &&& 0xFF = 0xA5))
#guard decide (((0x8000000000000000 : BitVec 64) &&& 0x8000000000000000 = 0x8000000000000000 ∧ (0x8000000000000000 : BitVec 64) &&& 1 = 0) ↔ ((0x8000000000000000 : BitVec 64) &&& 0x8000000000000001 = 0x8000000000000000))
#guard decide (((0 : BitVec 0) &&& 0 = 0 ∧ (0 : BitVec 0) &&& 0 = 0) ↔ ((0 : BitVec 0) &&& 0 = 0))
-- Premises matter: contradictory overlap permits a false union rewrite.
#guard ((0 : BitVec 4) &&& 1) != ((1 : BitVec 4) &&& 1)
#guard !decide (((1 : BitVec 4) &&& 1 = 0 ∧ (1 : BitVec 4) &&& 1 = 1) ↔ ((1 : BitVec 4) &&& (1 ||| 1) = (0 ||| 1)))
-- Equality on an out-of-mask literal may be impossible in the original.
#guard ((2 : BitVec 4) &&& 1) != 2
#guard !decide (((2 : BitVec 4) &&& 1 = 2 ∧ (2 : BitVec 4) &&& 2 = 2) ↔ ((2 : BitVec 4) &&& (1 ||| 2) = (2 ||| 2)))
