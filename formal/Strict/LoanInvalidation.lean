-- SPDX-License-Identifier: Apache-2.0
import Strict.Validator

/-!
Shared-loan invalidation while another reader remains. Canonical roots
and unique slot identity are supplied by the frontend. No reuse of a
released slot while old aliases can still exist is modeled.
-/
namespace Strict

-- Keep the existing audit policy: List.mem_erase_of_ne currently
-- introduces Classical.choice. A direct induction on natural slots suffices.
private theorem erase_preserves_other {xs : List Nat} {i j : Nat}
    (different : j ≠ i) (member : j ∈ xs) : j ∈ xs.erase i := by
  induction xs with
  | nil => contradiction
  | cons x xs ih =>
    by_cases same : x = i
    · subst x
      rw [List.erase_cons_head]
      exact (List.mem_cons.mp member).resolve_left different
    · rw [List.erase_cons_tail (by simp [same])]
      rcases List.mem_cons.mp member with head | tail
      · exact List.mem_cons.mpr (.inl head)
      · exact List.mem_cons.mpr (.inr (ih tail))

theorem end_one_share_retains_other {e : Context} {c : Cell} {i j : Nat}
    (valid : c.Valid) (live : c.phase = .live)
    (ended : Legal e c (.endShare i))
    (other : j ∈ c.readers) (distinct : j ≠ i) (n : Nat) :
    Legal e (effect c (.endShare i)) (.via j) ∧
    ¬ Legal e (effect c (.endShare i)) (.via i) ∧
    ¬ Legal e (effect c (.endShare i)) (.resize n) := by
  have still : j ∈ c.readers.erase i :=
    erase_preserves_other distinct other
  have active : ¬ (effect c (.endShare i)).Idle := by
    intro idle
    have vacant : c.readers.erase i = [] := idle.1
    rw [vacant] at still
    exact List.not_mem_nil still
  exact ⟨by simp [Legal, effect, live, still],
    ended_share_unreadable valid ended,
    (live_loan_blocks_invalidation (e := e) active n).2.2.2⟩

theorem end_last_share_allows_resize {e : Context} {c : Cell} {i : Nat}
    (valid : c.Valid) (live : c.phase = .live)
    (only : c.readers = [i]) (n : Nat) :
    Legal e (effect c (.endShare i)) (.resize n) ∧
    ¬ Legal e (effect (effect c (.endShare i)) (.resize n)) (.via i) := by
  have noWriter : c.writer = none := by
    by_cases h : c.writer = none
    · exact h
    · have empty := valid.2.1 h
      rw [only] at empty
      contradiction
  simp [Legal, effect, Cell.Idle, only, live, noWriter, Cell.owned]

end Strict
