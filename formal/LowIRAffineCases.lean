-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRAffine
open Strict.LowIRAffine

private def left : List (Step 8) := [.mul 8, .add 1]
private def right : List (Step 8) := [.mul 8]
#guard (summarize left).scale == (summarize right).scale
#guard (summarize left).offset - (summarize right).offset == 8
#guard eval left (255 : BitVec 8) - eval right 255 == 8
#guard eval left (127 : BitVec 8) - eval right 127 == 8

private def compound : List (Step 8) := [.sub 5, .mul 7, .add 2]
#guard (summarize compound).scale == 7
#guard (summarize compound).offset == 9
#guard (summarize compound).apply 250 == eval compound 250

private def wrapping : List (Step 8) := [.mul 128, .mul 2, .add 5]
#guard (summarize wrapping).scale == 0
#guard (summarize wrapping).offset == 0
#guard eval wrapping 255 == 0

-- Equal normalized scales do not authorize a rewrite for different roots.
#guard eval left (2 : BitVec 8) - eval right 1 !=
  (summarize left).offset - (summarize right).offset
-- Unequal normalized scales do not authorize constant offset subtraction.
#guard eval ([.mul 2] : List (Step 8)) 1 - eval ([.mul 3] : List (Step 8)) 1 != 0
#guard eval ([.sub 1] : List (Step 64)) 0 == 0xffffffffffffffff
#guard eval ([.add 1] : List (Step 1)) 1 == 0
