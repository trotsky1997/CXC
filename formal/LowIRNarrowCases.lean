-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRNarrow
open Strict.LowIRNarrow

#guard (evaluate .add (255 : BitVec 16) 1).setWidth 8 == 0
#guard evaluate .add (255 : BitVec 8) 1 == 0
#guard (evaluate .sub (0 : BitVec 16) 1).setWidth 8 == 255
#guard evaluate .sub (0 : BitVec 8) 1 == 255
#guard (evaluate .mul (65535 : BitVec 32) 3).setWidth 16 == 65533
#guard evaluate .mul (65535 : BitVec 16) 3 == 65533

-- Selected low bits of a sign-extended input and of a literal.
private def negative : BitVec 8 := 255
#guard (negative.signExtend 16).setWidth 8 == negative
#guard (evaluate .add (negative.signExtend 16) 2).setWidth 8 == evaluate .add negative 2
#guard (evaluate .sub (negative.signExtend 16) 0x0102).setWidth 8 == evaluate .sub negative 2

-- Widening, rather than truncating, does not satisfy the width premise.
#guard (evaluate .add (255 : BitVec 8) 1).setWidth 16 != evaluate .add (255 : BitVec 16) 1
-- Choosing a different candidate low operand breaks substitution.
#guard (evaluate .add (257 : BitVec 16) 2).setWidth 8 != evaluate .add (7 : BitVec 8) 2
-- Value equality is not equality of signed overflow status.
#guard (evaluate .add (127 : BitVec 16) 1).setWidth 8 == evaluate .add (127 : BitVec 8) 1
#guard !(127 : BitVec 16).saddOverflow 1
#guard (127 : BitVec 8).saddOverflow 1
