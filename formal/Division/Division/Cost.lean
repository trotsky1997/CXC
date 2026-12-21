-- SPDX-License-Identifier: Apache-2.0
import Division.Unsigned

/-! Source loop body counts. Each successful left shift in the original
implementation adds one ascending and one descending iteration. A nonempty
quotient needs one final trial. Instructions outside loops and processor
timings are separate measurements. -/
namespace Division

def original (a b : Nat) : Nat → Nat
  | 0 => 1
  | n + 1 => if b ≤ a / 2 then original a (b * 2) n + 2 else 1

def oldCost (a b : Nat) : Nat :=
  if b = 0 ∨ a < b then 0 else original a b 128

def cost (a b : Nat) : Nat :=
  if choose a b = .binary then gap a b + 1 else 0

theorem old_count {a b fuel : Nat} (hb : 0 < b) (bound : (a / b).log2 ≤ fuel) :
    original a b fuel = 2 * (a / b).log2 + 1 := by
  induction fuel generalizing b with
  | zero => simp [original, Nat.eq_zero_of_le_zero bound]
  | succ n ih =>
    have grow : b ≤ a / 2 ↔ 2 ≤ a / b := by
      rw [Nat.le_div_iff_mul_le (by decide), Nat.le_div_iff_mul_le hb, Nat.mul_comm b 2]
    rw [original]
    split
    · rename_i go
      have log : (a / b).log2 = (a / (b * 2)).log2 + 1 := by
        rw [Nat.log2_def, if_pos (grow.mp go), Nat.div_div_eq_div_mul]
      rw [ih (by omega) (by omega)]
      omega
    · rename_i stop
      rw [Nat.log2_def, if_neg (mt grow.mpr stop)]

theorem binary_guard {a b : Nat} (h : choose a b = .binary) :
    0 < b ∧ b ≤ a / 4 ∧ radix ≤ b := by
  unfold choose at h
  split at h <;> try contradiction
  split at h <;> try contradiction
  split at h <;> try contradiction
  split at h <;> try contradiction
  split at h <;> try contradiction
  split at h <;> try contradiction
  split at h <;> try contradiction
  exact ⟨by omega, by omega, by omega⟩

/-- Alignment can overestimate the highest quotient bit by one. -/
theorem gap_bound {a b : Nat} (ha : a < limit) (hb : 0 < b) (ba : b ≤ a) :
    gap a b ≤ (a / b).log2 + 1 := by
  have hi := (Nat.div_lt_iff_lt_mul hb).mp (Nat.lt_log2_self (n := a / b))
  have full := Nat.lt_of_lt_of_le hi (Nat.mul_le_mul_left _ (Nat.le_of_lt (Nat.lt_log2_self (n := b))))
  rw [← Nat.pow_add] at full
  have less := (Nat.log2_lt (by omega : a ≠ 0)).mpr full
  have bits := (align ha hb ba).2.1
  omega

/-- Every nonzero quotient saves at least one loop body. -/
theorem saves_iterations {a b : Nat} (ha : a < limit) (hb : 0 < b) (ba : b ≤ a) :
    cost a b < oldCost a b := by
  have pos : 1 ≤ a / b := (Nat.le_div_iff_mul_le hb).mpr (by simpa using ba)
  have small := Nat.lt_of_le_of_lt (Nat.div_le_self a b) ha
  have fuel := (Nat.log2_lt (by omega : a / b ≠ 0)).mpr small
  rw [oldCost, if_neg (by omega), old_count hb (by omega)]
  unfold cost
  split
  · rename_i h
    have four : 4 ≤ a / b := (Nat.le_div_iff_mul_le hb).mpr (by
      have := (binary_guard h).2.1
      omega)
    have log : 2 ≤ (a / b).log2 := (Nat.le_log2 (by omega)).mpr four
    have := gap_bound ha hb ba
    omega
  · omega

theorem cost_cap {a b : Nat} (ha : a < limit) : cost a b ≤ 96 := by
  unfold cost
  split
  · rename_i h
    obtain ⟨pos, ge, width⟩ := binary_guard h
    have bits := (align ha pos (by omega)).2.1
    have high := (Nat.log2_lt (by omega : a ≠ 0)).mpr ha
    have low : 32 ≤ b.log2 := (Nat.le_log2 (by omega)).mpr width
    omega
  · decide

theorem no_extra_work {a b : Nat} (ha : a < limit) : cost a b ≤ oldCost a b := by
  by_cases has : 0 < b ∧ b ≤ a
  · exact Nat.le_of_lt (saves_iterations ha has.1 has.2)
  · unfold cost
    split
    · rename_i h
      obtain ⟨pos, le, _⟩ := binary_guard h
      exact False.elim (has ⟨pos, by omega⟩)
    · exact Nat.zero_le _

end Division
