-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRMask

open Strict.LowIRMask

-- Keep and clear branches with a sound overapproximation.
#guard decide (covers (5 : BitVec 8) 7)
#guard ((7 : BitVec 8) &&& ~~~(15 : BitVec 8)) == 0
#guard ((5 : BitVec 8) &&& 15) == 5
#guard ((7 : BitVec 8) &&& 248) == 0
#guard ((5 : BitVec 8) &&& 248) == 0

-- Boundary values: high bit at full width, and width one.
#guard decide (covers (0x8000000000000000 : BitVec 64) 0x8000000000000000)
#guard ((0x8000000000000000 : BitVec 64) &&& BitVec.allOnes 64) == 0x8000000000000000
#guard decide (covers (1 : BitVec 1) 1)
#guard ((1 : BitVec 1) &&& 0) == 0

-- Without sound possible bits, both rewrite conditions can hold and
-- their claimed equalities can be false.
#guard !decide (covers (8 : BitVec 8) 7)
#guard ((7 : BitVec 8) &&& ~~~(7 : BitVec 8)) == 0
#guard ((8 : BitVec 8) &&& 7) != 8
#guard ((7 : BitVec 8) &&& 8) == 0
#guard ((8 : BitVec 8) &&& 8) != 0
