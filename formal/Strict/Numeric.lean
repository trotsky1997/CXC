-- SPDX-License-Identifier: Apache-2.0
import Std

namespace Strict

/-- Closed intervals over mathematical integers. The frontend supplies ranges
after promotions and the bounds of the actual target type. -/
structure Span where
  lo : Int
  hi : Int
  deriving Repr, DecidableEq

def Span.Holds (a : Span) (x : Int) : Prop := a.lo ≤ x ∧ x ≤ a.hi

inductive Numeric where
  | add (lhs rhs target : Span)
  | narrow (src target : Span)
  | shiftCount (count : Span) (width : Nat)
  | signedDivRem (lhs rhs : Span) (minimum : Int)
  deriving Repr, DecidableEq

/-- These are suboperation obligations. Division assumes representable
operands of one promoted signed type. Shift counts use the promoted width. -/
def Numeric.Safe : Numeric → Prop
  | .add a b dst =>
    a.lo ≤ a.hi ∧ b.lo ≤ b.hi ∧
    ∀ x y : Int, a.Holds x → b.Holds y → dst.Holds (x + y)
  | .narrow a dst => a.lo ≤ a.hi ∧ ∀ x : Int, a.Holds x → dst.Holds x
  | .shiftCount a width => a.lo ≤ a.hi ∧ ∀ x : Int, a.Holds x → 0 ≤ x ∧ x < (width : Int)
  | .signedDivRem a b minVal =>
    a.lo ≤ a.hi ∧ b.lo ≤ b.hi ∧
    ∀ x y : Int, a.Holds x → b.Holds y → y ≠ 0 ∧ ¬ (x = minVal ∧ y = -1)

def Numeric.check : Numeric → Bool
  | .add a b dst => decide
    (a.lo ≤ a.hi ∧ b.lo ≤ b.hi ∧ dst.lo ≤ a.lo + b.lo ∧ a.hi + b.hi ≤ dst.hi)
  | .narrow a dst => decide (a.lo ≤ a.hi ∧ dst.lo ≤ a.lo ∧ a.hi ≤ dst.hi)
  | .shiftCount a width => decide (a.lo ≤ a.hi ∧ 0 ≤ a.lo ∧ a.hi < (width : Int))
  | .signedDivRem a b minVal => decide
    (a.lo ≤ a.hi ∧ b.lo ≤ b.hi ∧ (0 < b.lo ∨ b.hi < 0) ∧
      ((minVal < a.lo ∨ a.hi < minVal) ∨ (-1 < b.lo ∨ b.hi < -1)))

private theorem outside (x : Int) (s : Span) :
    (x < s.lo ∨ s.hi < x) ↔ ¬ s.Holds x := by
  constructor
  · intro excluded mem
    exact excluded.elim (Int.not_lt_of_ge mem.1) (Int.not_lt_of_ge mem.2)
  · intro excluded
    rcases Int.lt_or_le x s.lo with low | low
    · exact .inl low
    rcases Int.lt_or_le s.hi x with high | high
    · exact .inr high
    exact False.elim (excluded ⟨low, high⟩)

theorem Numeric.check_iff (op : Numeric) : op.check = true ↔ op.Safe := by
  cases op with
  | add a b dst =>
    simp only [check, Safe, decide_eq_true_eq]
    constructor
    · intro ⟨left, right, low, high⟩
      refine ⟨left, right, fun _ _ x y => ?_⟩
      exact ⟨Int.le_trans low (Int.add_le_add x.1 y.1),
        Int.le_trans (Int.add_le_add x.2 y.2) high⟩
    · intro ⟨left, right, all⟩
      have low := all a.lo b.lo ⟨Int.le_refl _, left⟩ ⟨Int.le_refl _, right⟩
      have high := all a.hi b.hi ⟨left, Int.le_refl _⟩ ⟨right, Int.le_refl _⟩
      exact ⟨left, right, low.1, high.2⟩
  | narrow a dst =>
    simp only [check, Safe, decide_eq_true_eq]
    constructor
    · intro ⟨ordered, low, high⟩
      exact ⟨ordered, fun _ x => ⟨Int.le_trans low x.1, Int.le_trans x.2 high⟩⟩
    · intro ⟨ordered, all⟩
      exact ⟨ordered, (all a.lo ⟨Int.le_refl _, ordered⟩).1,
        (all a.hi ⟨ordered, Int.le_refl _⟩).2⟩
  | shiftCount a width =>
    simp only [check, Safe, decide_eq_true_eq]
    constructor
    · intro ⟨ordered, low, high⟩
      exact ⟨ordered, fun _ x => ⟨Int.le_trans low x.1, Int.lt_of_le_of_lt x.2 high⟩⟩
    · intro ⟨ordered, all⟩
      exact ⟨ordered, (all a.lo ⟨Int.le_refl _, ordered⟩).1,
        (all a.hi ⟨ordered, Int.le_refl _⟩).2⟩
  | signedDivRem a b minVal =>
    simp only [check, Safe, decide_eq_true_eq, outside]
    constructor
    · intro ⟨left, right, nonzero, valid⟩
      refine ⟨left, right, fun x y hx hy => ⟨?_, ?_⟩⟩
      · intro h
        exact nonzero (h ▸ hy)
      · intro ⟨h, k⟩
        exact valid.elim (fun bad => bad (h ▸ hx)) (fun bad => bad (k ▸ hy))
    · intro ⟨left, right, all⟩
      refine ⟨left, right, fun zero => ?_, ?_⟩
      · exact (all a.lo 0 ⟨Int.le_refl _, left⟩ zero).1 rfl
      · by_cases h : a.lo ≤ minVal ∧ minVal ≤ a.hi
        · exact .inr fun negOne => (all minVal (-1) h negOne).2 ⟨rfl, rfl⟩
        · exact .inl h

end Strict
