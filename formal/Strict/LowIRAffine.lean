-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
The unflagged modular add/subtract/multiply-by-constant portion of the
LowIR affine_difference walk. Steps are listed from outermost to
innermost with the literal on the right. Shifts, poison/flags, SSA root
resolution, instruction counts and effects are not modeled.
-/
namespace Strict.LowIRAffine

inductive Step (w : Nat) where
  | add (literal : BitVec w)
  | sub (literal : BitVec w)
  | mul (literal : BitVec w)
  deriving Repr

def Step.apply {w : Nat} (step : Step w) (x : BitVec w) : BitVec w :=
  match step with
  | .add k => x + k
  | .sub k => x - k
  | .mul k => x * k

def eval {w : Nat} (steps : List (Step w)) (x : BitVec w) : BitVec w :=
  match steps with
  | [] => x
  | step :: rest => step.apply (eval rest x)

structure Affine (w : Nat) where
  scale : BitVec w
  offset : BitVec w
  deriving Repr

def Affine.apply {w : Nat} (a : Affine w) (x : BitVec w) : BitVec w :=
  x * a.scale + a.offset

def advance {w : Nat} (a : Affine w) (step : Step w) : Affine w :=
  match step with
  | .add k => {a with offset := a.offset + k * a.scale}
  | .sub k => {a with offset := a.offset + (0 - k) * a.scale}
  | .mul k => {a with scale := a.scale * k}

def collect {w : Nat} (steps : List (Step w)) (a : Affine w) : Affine w :=
  match steps with
  | [] => a
  | step :: rest => collect rest (advance a step)

def summarize {w : Nat} (steps : List (Step w)) : Affine w :=
  collect steps ⟨1, 0⟩

theorem advance_sound {w : Nat} (a : Affine w) (step : Step w) (x : BitVec w) :
    (advance a step).apply x = a.apply (step.apply x) := by
  cases step with
  | add k =>
    simp only [advance, Affine.apply, Step.apply, BitVec.add_mul]
    ac_rfl
  | sub k =>
    simp only [advance, Affine.apply, Step.apply,
      BitVec.sub_eq_add_neg, BitVec.add_mul]
    ac_rfl
  | mul k =>
    simp only [advance, Affine.apply, Step.apply, BitVec.mul_assoc]
    rw [BitVec.mul_comm a.scale k]

theorem collect_sound {w : Nat} (steps : List (Step w)) (a : Affine w) (x : BitVec w) :
    (collect steps a).apply x = a.apply (eval steps x) := by
  induction steps generalizing a with
  | nil => rfl
  | cons step rest ih =>
    rw [collect, eval, ih, advance_sound]

theorem summarize_sound {w : Nat} (steps : List (Step w)) (x : BitVec w) :
    (summarize steps).apply x = eval steps x := by
  simpa [summarize, Affine.apply] using collect_sound steps ⟨1, 0⟩ x

theorem same_scale_difference {w : Nat} (left right : List (Step w)) (x : BitVec w)
    (same : (summarize left).scale = (summarize right).scale) :
    eval left x - eval right x = (summarize left).offset - (summarize right).offset := by
  rw [← summarize_sound left x, ← summarize_sound right x]
  simp only [Affine.apply, same]
  apply BitVec.sub_eq_iff_eq_add.mpr
  have h := BitVec.sub_add_cancel (summarize left).offset (summarize right).offset
  calc
    x * (summarize right).scale + (summarize left).offset =
        x * (summarize right).scale +
        ((summarize left).offset - (summarize right).offset + (summarize right).offset) := by rw [h]
    _ = (summarize left).offset - (summarize right).offset +
        (x * (summarize right).scale + (summarize right).offset) := by ac_rfl

end Strict.LowIRAffine
