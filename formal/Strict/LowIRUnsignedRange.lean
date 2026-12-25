-- SPDX-License-Identifier: Apache-2.0
import Std

/-! Value-range contract of unsigned_ranges.cpp: given sound operand bounds,
    accepted arithmetic endpoints bound the mathematical result below 2^w.
    The model does not establish the soundness of incoming SSA ranges. -/
namespace Strict.LowIRUnsignedRange

structure Interval where
  low : Nat
  high : Nat
  deriving DecidableEq, Repr

def Contains (r : Interval) (n : Nat) : Prop := r.low ≤ n ∧ n ≤ r.high

instance (r : Interval) (n : Nat) : Decidable (Contains r n) := by
  unfold Contains
  infer_instance

inductive Arithmetic where
  | add | sub | mul

def endpoints (op : Arithmetic) (a b : Interval) : Interval :=
  match op with
  | .add => ⟨a.low + b.low, a.high + b.high⟩
  | .sub => ⟨a.low - b.high, a.high - b.low⟩
  | .mul => ⟨a.low * b.low, a.high * b.high⟩

def ordered (op : Arithmetic) (a b : Interval) : Prop :=
  match op with
  | .sub => b.high ≤ a.low
  | _ => True

def concrete (op : Arithmetic) (x y : Nat) : Nat :=
  match op with
  | .add => x + y
  | .sub => x - y
  | .mul => x * y

theorem subtraction_order {a b : Interval} {x y : Nat}
    (hx : Contains a x) (hy : Contains b y) (h : b.high ≤ a.low) : y ≤ x :=
  Nat.le_trans hy.2 (Nat.le_trans h hx.1)

theorem endpoints_sound (op : Arithmetic) {a b : Interval} {x y : Nat}
    (hx : Contains a x) (hy : Contains b y) :
    Contains (endpoints op a b) (concrete op x y) := by
  cases op
  · exact ⟨Nat.add_le_add hx.1 hy.1, Nat.add_le_add hx.2 hy.2⟩
  · exact ⟨Nat.le_trans (Nat.sub_le_sub_left hy.2 a.low)
      (Nat.sub_le_sub_right hx.1 y),
      Nat.le_trans (Nat.sub_le_sub_right hx.2 y)
      (Nat.sub_le_sub_left hy.1 a.high)⟩
  · exact ⟨Nat.mul_le_mul hx.1 hy.1, Nat.mul_le_mul hx.2 hy.2⟩

theorem high_no_wrap (w : Nat) (op : Arithmetic) {a b : Interval} {x y : Nat}
    (hx : Contains a x) (hy : Contains b y)
    (cap : (endpoints op a b).high < 2 ^ w) :
    concrete op x y < 2 ^ w :=
  Nat.lt_of_le_of_lt (endpoints_sound op hx hy).2 cap

theorem accepted_result (w : Nat) (op : Arithmetic) {a b : Interval} {x y : Nat}
    (hx : Contains a x) (hy : Contains b y)
    (order : ordered op a b)
    (cap : (endpoints op a b).high < 2 ^ w) :
    concrete op x y < 2 ^ w ∧ (op = .sub → y ≤ x) := by
  refine ⟨high_no_wrap w op hx hy cap, ?_⟩
  intro isSub
  subst op
  exact subtraction_order hx hy order

end Strict.LowIRUnsignedRange
