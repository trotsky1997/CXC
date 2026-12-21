-- SPDX-License-Identifier: Apache-2.0
import Strict.Boundaries

namespace Strict

instance (c : Cell) : Decidable c.Valid := by
  unfold Cell.Valid Cell.Idle
  infer_instance

def wellFormed (w : World) : Bool := w.all fun c => decide c.Valid

theorem wellFormed_iff (w : World) : wellFormed w = true ↔ WellFormed w := by
  simp only [wellFormed, List.all_eq_true, decide_eq_true_eq]
  constructor
  · exact fun all _ _ get => all _ (List.mem_of_getElem? get)
  · intro valid c mem
    obtain ⟨i, h⟩ := List.mem_iff_getElem?.mp mem
    exact valid i c h

/-- The public entry point validates input worlds and starts with no grants. -/
def validate (p : Cmd) (m : Mode) (w : World) : Bool :=
  wellFormed w && (check p {mode := m} w).isSome

theorem validated {p : Cmd} {m : Mode} {w : World} {xs : List Frame}
    (ok : validate p m w = true) (path : Path {mode := m} p xs) :
    ∃ z, Safe w xs z ∧ WellFormed z := by
  simp only [validate, Bool.and_eq_true, wellFormed_iff, Option.isSome_iff_exists] at ok
  obtain ⟨valid, _, pass⟩ := ok
  obtain ⟨z, _, safe⟩ := sound path valid pass
  exact ⟨z, safe, safe.post⟩

theorem validated_verified {p : Cmd} {w : World} {xs : List Frame}
    (ok : validate p .verified w = true) (path : Path {mode := .verified} p xs) :
    ∀ f ∈ xs, ¬ f.Boundary := by
  simp only [validate, Bool.and_eq_true, wellFormed_iff, Option.isSome_iff_exists] at ok
  obtain ⟨valid, _, pass⟩ := ok
  exact verified_closed rfl path valid pass

-- A direct decidable proof for natural slots keeps this lemma constructive.
private theorem erased {xs : List Nat} (nodup : xs.Nodup) (i : Nat) : i ∉ xs.erase i := by
  induction xs with
  | nil => simp
  | cons x xs ih =>
    obtain ⟨fresh, distinct⟩ := List.nodup_cons.mp nodup
    by_cases same : x = i
    · subst x
      rw [List.erase_cons_head]
      exact fresh
    · rw [List.erase_cons_tail (by simp [same])]
      intro mem
      exact (List.mem_cons.mp mem).elim (Ne.symm same) (ih distinct)

theorem ended_share_unreadable {c : Cell} {e : Context} {i : Nat} (valid : c.Valid)
    (pre : Legal e c (.endShare i)) :
    ¬ Legal e (effect c (.endShare i)) (.via i) := by
  have noWriter : c.writer = none := by
    by_cases h : c.writer = none
    · exact h
    · have mem : i ∈ c.readers := pre
      rw [valid.2.1 h] at mem
      contradiction
  have gone : i ∉ c.readers.erase i := erased valid.1 i
  simp [Legal, effect, noWriter, gone]

theorem ended_claim_unreadable {c : Cell} {e : Context} {i : Nat} (valid : c.Valid)
    (pre : Legal e c (.endClaim i)) :
    ¬ Legal e (effect c (.endClaim i)) (.via i) := by
  have writer : c.writer = some i := pre
  have noReaders := valid.2.1 (by simp [writer])
  simp [Legal, effect, noReaders]

end Strict
