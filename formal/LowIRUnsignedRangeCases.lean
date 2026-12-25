-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRUnsignedRange
open Strict.LowIRUnsignedRange

#guard decide (endpoints .add ⟨2, 90⟩ ⟨4, 20⟩ = ⟨6, 110⟩)
#guard decide (Contains (endpoints .add ⟨2, 90⟩ ⟨4, 20⟩) (concrete .add 15 7))
#guard decide (endpoints .sub ⟨30, 60⟩ ⟨5, 20⟩ = ⟨10, 55⟩)
#guard decide (Contains (endpoints .sub ⟨30, 60⟩ ⟨5, 20⟩) (concrete .sub 30 20))
#guard decide (Contains (endpoints .sub ⟨30, 60⟩ ⟨5, 20⟩) (concrete .sub 60 5))
#guard decide (endpoints .mul ⟨2, 5⟩ ⟨3, 6⟩ = ⟨6, 30⟩)
#guard decide (Contains (endpoints .mul ⟨2, 5⟩ ⟨3, 6⟩) (concrete .mul 5 6))
#guard (endpoints .add ⟨0, 2147483647⟩ ⟨1, 2147483648⟩).high == 4294967295
#guard (endpoints .add ⟨0, 4294967295⟩ ⟨1, 1⟩).high == 4294967296
#guard (endpoints .mul ⟨0, 65535⟩ ⟨0, 65537⟩).high == 4294967295
#guard (endpoints .mul ⟨0, 65536⟩ ⟨0, 65536⟩).high == 4294967296
-- Natural subtraction saturates; without the order test unsigned subtraction can wrap.
#guard concrete .sub 1 2 == 0
#guard (1 : BitVec 32) - 2 == 4294967295
-- A false incoming range premise cannot justify a downstream no-wrap tag.
#guard !decide (Contains ⟨0, 1⟩ 4294967295)
#guard concrete .add 4294967295 1 == 4294967296
