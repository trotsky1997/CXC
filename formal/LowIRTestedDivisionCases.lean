-- SPDX-License-Identifier: Apache-2.0
import Strict.LowIRTestedDivision
open Strict.LowIRTestedDivision

#guard (13 : BitVec 8).sdiv 4 == (13 : BitVec 8) >>> 2
#guard (13 : BitVec 8).srem 4 == (13 : BitVec 8) &&& 3
#guard (127 : BitVec 8).sdiv 64 == (127 : BitVec 8) >>> 6
#guard (127 : BitVec 8).srem 64 == (127 : BitVec 8) &&& 63
#guard (0 : BitVec 8).sdiv 2 == 0
#guard (0 : BitVec 8).srem 2 == 0
#guard (2147483647 : BitVec 32).sdiv 1024 == (2147483647 : BitVec 32) >>> 10
#guard (2147483647 : BitVec 32).srem 1024 == (2147483647 : BitVec 32) &&& 1023
#guard (9223372036854775807 : BitVec 64).sdiv 4294967296 == (9223372036854775807 : BitVec 64) >>> 32
#guard (9223372036854775807 : BitVec 64).srem 4294967296 == (9223372036854775807 : BitVec 64) &&& 4294967295
-- Negative dividend invalidates both rewrite premises.
#guard (-13 : BitVec 8).sdiv 4 != (-13 : BitVec 8) >>> 2
#guard (-13 : BitVec 8).srem 4 != (-13 : BitVec 8) &&& 3
-- Sign-bit divisor and non-power-of-two divisor are not legal replacements.
#guard (127 : BitVec 8).srem 128 == 127
#guard (128 : BitVec 8).msb
#guard (13 : BitVec 8).sdiv 3 != (13 : BitVec 8) >>> 1
#guard (13 : BitVec 8).srem 3 != (13 : BitVec 8) &&& 2
