-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRScaledCounter
open Strict.LowIRScaledCounter

#guard original (5 : BitVec 8) 3 2 11 0 == 77
#guard reduced (5 : BitVec 8) 3 2 11 0 == 77
#guard original (5 : BitVec 8) 3 2 11 2 == 143
#guard reduced (5 : BitVec 8) 3 2 11 2 == 143
#guard original (250 : BitVec 8) 7 3 11 3 == 198
#guard reduced (250 : BitVec 8) 7 3 11 3 == 198
#guard original (2 : BitVec 8) (-3) 4 13 7 == reduced (2 : BitVec 8) (-3) 4 13 7
#guard original (4294967294 : BitVec 32) 5 9 31 19 == reduced (4294967294 : BitVec 32) 5 9 31 19
#guard original (18446744073709551613 : BitVec 64) 19 3 17 11 == reduced (18446744073709551613 : BitVec 64) 19 3 17 11
#guard reduced (2 : BitVec 8) 0 4 13 7 == 78
#guard original (5 : BitVec 8) 3 2 0 9 == 0
#guard original (5 : BitVec 8) 3 2 11 10 - original (5 : BitVec 8) 3 6 11 10 == 212
-- Changing the factor invalidates the step reuse premise.
#guard ((5 : BitVec 8) + 3 + 2) * 13 != ((5 : BitVec 8) + 2) * 11 + 3 * 11
-- Widening through a sign boundary is not the same same-width recurrence.
#guard (((127 : BitVec 8) + 1).signExtend 16) * 11 != ((127 : BitVec 8).signExtend 16) * 11 + 11
