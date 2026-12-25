-- SPDX-License-Identifier: Apache-2.0
import Strict.Transport

/-!
Destination checks for a merged lifetime bound. The model's bound is
an overapproximation of all captured lexical obligations, not a runtime
reference count or a proof of race freedom.
-/
namespace Strict.Transport

theorem allow_max (a b : Nat) (target : Destination) :
    allow (max a b) target = (allow a target && allow b target) := by
  have zero : max a b = 0 ↔ a = 0 ∧ b = 0 := by
    constructor
    · intro h
      exact ⟨Nat.eq_zero_of_le_zero (h ▸ Nat.le_max_left a b),
        Nat.eq_zero_of_le_zero (h ▸ Nat.le_max_right a b)⟩
    · intro h
      simp [h.1, h.2]
  cases target with
  | caller =>
    apply Bool.eq_iff_iff.mpr
    simp [allow, zero]
  | task grant =>
    cases grant with
    | false =>
      apply Bool.eq_iff_iff.mpr
      simp [allow, zero]
    | true => rfl
  | slot d =>
    apply Bool.eq_iff_iff.mpr
    simp [allow, Nat.max_le]

theorem choose_destination (b : Bounds) (p q : Payload) (target : Destination) :
    allow (inspect b (.choose p q)) target =
      (allow (inspect b p) target && allow (inspect b q) target) :=
  allow_max (inspect b p) (inspect b q) target

theorem bundle_destination (b : Bounds) (p q : Payload) (target : Destination) :
    allow (inspect b (.bundle p q)) target =
      (allow (inspect b p) target && allow (inspect b q) target) :=
  allow_max (inspect b p) (inspect b q) target

theorem branch_destination (b : Bounds) (p q : Program) (i : Slot)
    (target : Destination) :
    allow (analyze (.branch p q) b i) target =
      (allow (analyze p b i) target && allow (analyze q b i) target) :=
  allow_max (analyze p b i) (analyze q b i) target

end Strict.Transport
