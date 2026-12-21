-- SPDX-License-Identifier: Apache-2.0
import Strict.Analysis

/-!
A sufficient disjointness rule for two tasks on canonical roots. A root
shared by both tasks must be read-only on both sides. No unknown effect is
allowed, even behind a grant. This model has no atomics, locks or scheduler.
-/
namespace Strict.Parallel

abbrev Access := Nat × Op

def summary : Cmd → List Access
  | .skip => []
  | .step i a => [(i, a)]
  | .seq a b | .fork a b => summary a ++ summary b
  | .loop _ body | .grant _ body => summary body

def accesses (xs : List Frame) : List Access :=
  xs.filterMap fun
    | .step _ i a => some (i, a)
    | .grant _ _ => none

def known : Op → Bool
  | .raw _ => false
  | _ => true

/-- Conservatively count even loan bookkeeping and exclusive access as writes. -/
def readOnly : Op → Bool
  | .read | .index _ _ | .numeric _ => true
  | _ => false

def compatible (a b : Cmd) : Bool :=
  (summary a).all (fun x => known x.2) &&
  (summary b).all (fun y => known y.2) &&
  (summary a).all (fun x => (summary b).all fun y =>
    x.1 != y.1 || (readOnly x.2 && readOnly y.2))

def Separated (xs ys : List Frame) : Prop :=
  (∀ x ∈ accesses xs, known x.2 = true) ∧
  (∀ y ∈ accesses ys, known y.2 = true) ∧
  ∀ x ∈ accesses xs, ∀ y ∈ accesses ys,
    x.1 = y.1 → readOnly x.2 = true ∧ readOnly y.2 = true

theorem covers {e : Context} {p : Cmd} {xs : List Frame} (path : Path e p xs) :
    ∀ x ∈ accesses xs, x ∈ summary p := by
  induction path with
  | skip | exit => simp [accesses]
  | step => simp [accesses, summary]
  | grant _ ih => exact ih
  | left _ ih => exact fun _ h => List.mem_append_left _ (ih _ h)
  | right _ ih => exact fun _ h => List.mem_append_right _ (ih _ h)
  | seq _ _ ih₁ ih₂ =>
    intro x h
    rw [show accesses (_ ++ _) = _ from List.filterMap_append] at h
    exact List.mem_append.mpr ((List.mem_append.mp h).imp (ih₁ _) (ih₂ _))
  | more _ _ ih₁ ih₂ =>
    intro x h
    rw [show accesses (_ ++ _) = _ from List.filterMap_append] at h
    exact (List.mem_append.mp h).elim (ih₁ _) (ih₂ _)

theorem separated {e : Context} {a b : Cmd} {xs ys : List Frame}
    (ok : compatible a b = true) (px : Path e a xs) (py : Path e b ys) :
    Separated xs ys := by
  simp only [compatible, Bool.and_eq_true, List.all_eq_true] at ok
  obtain ⟨⟨left, right⟩, pairs⟩ := ok
  refine ⟨fun _ hx => left _ (covers px _ hx), fun _ hy => right _ (covers py _ hy), ?_⟩
  intro x hx y hy same
  have pair := pairs x (covers px x hx) y (covers py y hy)
  simpa [same] using pair

/-- Both independent runs are legal, with no same-root pair involving a write.
This says nothing about accesses omitted from the input effect summaries. -/
theorem two_tasks {e : Context} {a b : Cmd} {xs ys : List Frame} {w : World}
    {ls rs : List World} (valid : WellFormed w)
    (left : check a e w = some ls) (right : check b e w = some rs)
    (ok : compatible a b = true) (px : Path e a xs) (py : Path e b ys) :
    (∃ l ∈ ls, Safe w xs l) ∧ (∃ r ∈ rs, Safe w ys r) ∧ Separated xs ys :=
  ⟨sound px valid left, sound py valid right, separated ok px py⟩

end Strict.Parallel
