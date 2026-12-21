-- SPDX-License-Identifier: Apache-2.0
import Division.Digits

namespace Division

inductive Route where
  | trap | less | one | short | narrow | power | chunks | binary
  deriving Repr, DecidableEq, Inhabited

/-- The guards in sdk/runtime/integer.cpp, in source order.
Right shifts of unsigned words are division by powers of two. -/
def choose (a b : Nat) : Route :=
  if b = 0 then .trap
  else if a < b then .less
  else if a / 2 < b then .one
  else if a / 4 < b then .short
  else if a < word then .narrow
  else if b &&& (b - 1) = 0 then .power
  else if b < radix then .chunks
  else .binary

def powerOfTwo (a b : Nat) : Nat × Nat :=
  (a >>> (127 - leading b), a &&& (b - 1))

def Route.out (a b : Nat) : Route → Option (Nat × Nat)
  | .trap => none
  | .less => some (0, a)
  | .one => some (1, a - b)
  | .short =>
    let residual := a - b * 2
    if b ≤ residual then some (3, residual - b) else some (2, residual)
  | .narrow => some ((a % word) / (b % word), (a % word) % (b % word))
  | .power => some (powerOfTwo a b)
  | .chunks => some (digits a b)
  | .binary => some (general a b)

/-- Obligations for variable shifts, arithmetic, narrowing, bit scans
and nonzero divisors. The binary case includes the full loop trace. -/
def Route.ready (a b : Nat) : Route → Prop
  | .trap => b = 0
  | .less => 0 < b
  | .one => 0 < b ∧ b ≤ a
  | .short => 0 < b ∧ b * 2 ≤ a ∧ b * 2 < limit
  | .narrow => 0 < b ∧ b < word ∧ a < word
  | .power => 0 < b ∧ 127 - leading b < 128
  | .chunks => 0 < b ∧ b < radix ∧ (first a b).x < word ∧
    safeChunk b (middle a b) ∧ safeChunk b (last a b)
  | .binary => 0 < b ∧ 0 < a ∧ gap a b < 128 ∧
    Bounded (gap a b + 1) ⟨0, a, b <<< gap a b⟩

def run (a b : Nat) := Route.out a b (choose a b)

def reference (a b : Nat) : Option (Nat × Nat) :=
  if b = 0 then none else some (a / b, a % b)

private theorem maskBit (k i : Nat) :
    (2 ^ k - 1 : Nat).testBit i = decide (i < k) := by
  induction k generalizing i with
  | zero => simp
  | succ k ih =>
    have pos := Nat.pow_pos (by decide : 0 < 2) (n := k)
    cases i with
    | zero =>
      rw [Nat.testBit_zero, Nat.pow_succ, decide_eq_true (Nat.succ_pos k)]
      exact decide_eq_true (by omega)
    | succ i =>
      rw [Nat.testBit_succ, Nat.pow_succ, show (2 ^ k * 2 - 1) / 2 = 2 ^ k - 1 by omega, ih]
      simp

private theorem mask (a k : Nat) : a &&& (2 ^ k - 1) = a % 2 ^ k := by
  apply Nat.eq_of_testBit_eq
  intro i
  rw [Nat.testBit_and, Nat.testBit_mod_two_pow, maskBit, Bool.and_comm]

theorem power_exact {a b : Nat} (hb : 0 < b) (fit : b < limit)
    (power : b &&& (b - 1) = 0) : powerOfTwo a b = (a / b, a % b) := by
  have bn : b ≠ 0 := by omega
  have lt := (Nat.log2_lt bn).mpr fit
  have eq : 127 - leading b = b.log2 := by unfold leading; omega
  have root : 2 ^ b.log2 = b := by
    have lo := Nat.log2_self_le bn
    have hi := Nat.lt_log2_self (n := b)
    by_cases same : 2 ^ b.log2 = b
    · exact same
    have under := Nat.testBit_of_two_pow_le_and_two_pow_add_one_gt (n := b - 1)
      (i := b.log2) (by omega) (by omega)
    have top := Nat.testBit_of_two_pow_le_and_two_pow_add_one_gt lo hi
    have clear := congrArg (fun n => Nat.testBit n b.log2) power
    simp only [Nat.testBit_and, top, under, Nat.zero_testBit] at clear
    contradiction
  have masked := mask a b.log2
  rw [root] at masked
  unfold powerOfTwo
  rw [eq, Nat.shiftRight_eq_div_pow, root, masked]

theorem unsigned_exact {a b : Nat} (ha : a < limit) (hb : b < limit) :
    Route.ready a b (choose a b) ∧ run a b = reference a b := by
  unfold run choose
  split
  · rename_i zero
    exact ⟨zero, by simp [Route.out, reference, zero]⟩
  rename_i nz
  have pos : 0 < b := Nat.pos_of_ne_zero nz
  rw [reference, if_neg nz]
  split
  · rename_i lt
    exact ⟨pos, by simp [Route.out, Nat.div_eq_of_lt lt, Nat.mod_eq_of_lt lt]⟩
  rename_i ge
  have ba : b ≤ a := by omega
  split
  · exact ⟨⟨pos, ba⟩, congrArg some (unique pos (by rw [Nat.mul_one]; omega) (by omega))⟩
  split
  · refine ⟨⟨pos, by omega, by omega⟩, ?_⟩
    simp only [Route.out]
    split
    · exact congrArg some (unique pos (by omega) (by omega))
    · exact congrArg some (unique pos (by omega) (by omega))
  split
  · rename_i narrow
    have bsmall := Nat.lt_of_le_of_lt ba narrow
    exact ⟨⟨pos, bsmall, narrow⟩, by simp [Route.out, Nat.mod_eq_of_lt narrow, Nat.mod_eq_of_lt bsmall]⟩
  split
  · rename_i power
    exact ⟨⟨pos, by omega⟩, congrArg some (power_exact pos hb power)⟩
  split
  · rename_i small
    obtain ⟨eq, good⟩ := digits_exact ha pos small
    exact ⟨⟨pos, small, good⟩, congrArg some eq⟩
  · obtain ⟨eq, trace⟩ := general_exact ha pos ba
    exact ⟨⟨pos, Nat.lt_of_lt_of_le pos ba, (align ha pos ba).1, trace⟩, congrArg some eq⟩

end Division
