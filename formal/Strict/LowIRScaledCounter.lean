-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
Modular value recurrence corresponding to the unflagged same-width
non-extended portion of StrengthReduction::add_counter.
Stride, offset and factor are fixed across steps; SSA/CFG and flags are
deliberately not modeled.
-/
namespace Strict.LowIRScaledCounter

def advance {w : Nat} (start stride : BitVec w) : Nat → BitVec w
  | 0 => start
  | n+1 => advance start stride n + stride

def original {w : Nat} (start stride offset factor : BitVec w) (n : Nat) : BitVec w :=
  (advance start stride n + offset) * factor

def reduced {w : Nat} (start stride offset factor : BitVec w) (n : Nat) : BitVec w :=
  advance ((start + offset) * factor) (stride * factor) n

theorem step_sound {w : Nat} (x stride offset factor : BitVec w) :
    ((x + stride) + offset) * factor = (x + offset) * factor + stride * factor := by
  calc
    ((x + stride) + offset) * factor = ((x + offset) + stride) * factor := by
      congr 1
      ac_rfl
    _ = (x + offset) * factor + stride * factor := BitVec.add_mul

theorem recurrence_sound {w : Nat} (start stride offset factor : BitVec w) (n : Nat) :
    original start stride offset factor n = reduced start stride offset factor n := by
  induction n with
  | zero => rfl
  | succ n ih =>
    change ((advance start stride n + stride) + offset) * factor =
      reduced start stride offset factor n + stride * factor
    rw [step_sound]
    change original start stride offset factor n + stride * factor = _
    rw [ih]

theorem shared_step {w : Nat} (start stride offsetA offsetB factor : BitVec w) (n : Nat) :
    original start stride offsetA factor (n+1) - original start stride offsetB factor (n+1) =
      original start stride offsetA factor n - original start stride offsetB factor n := by
  change ((advance start stride n + stride) + offsetA) * factor -
      ((advance start stride n + stride) + offsetB) * factor =
      (advance start stride n + offsetA) * factor - (advance start stride n + offsetB) * factor
  rw [step_sound, step_sound]
  symm
  apply BitVec.eq_sub_iff_add_eq.mpr
  rw [← BitVec.add_assoc, BitVec.sub_add_cancel]

end Strict.LowIRScaledCounter
