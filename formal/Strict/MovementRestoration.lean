-- SPDX-License-Identifier: Apache-2.0
import Strict.Movement

/-!
Restoration when the resolved consuming operation can affect either of
two distinct canonical owner roots. This is the exact two-cell instance
of the existing modeled select and check, not resolution of C++ aliases.
-/
namespace Strict.Movement

def restoreBoth (first second : Nat) : Cmd :=
  .seq (.step 0 (.store first))
    (.seq (.step 1 (.store second)) (.seq (.step 0 .read) (.step 1 .read)))

private theorem can_store {e : Context} {c : Cell} (h : Legal e c .consume)
    (n : Nat) : allows e c (.store n) = true := by
  apply (allows_iff e c (.store n)).mpr
  exact ⟨by simp [h.1], h.2⟩

private theorem can_read {e : Context} {c : Cell} (h : Legal e c .consume) :
    allows e c .read = true :=
  (allows_iff e c .read).mpr ⟨h.1, h.2.2⟩

theorem restore_both_candidates {e : Context} {a b : Cell}
    (left : Legal e a .consume) (right : Legal e b .consume)
    (n m : Nat) :
    check (.seq (select .consume [0,1]) (restoreBoth n m)) e [a,b] =
      some [[Cell.owned n, Cell.owned m], [Cell.owned n, Cell.owned m]] := by
  have ca := (allows_iff e a .consume).mpr left
  have cb := (allows_iff e b .consume).mpr right
  have sa := can_store left n
  have sb := can_store right m
  have spentN : allows e {phase := .spent} (.store n) = true := rfl
  have spentM : allows e {phase := .spent} (.store m) = true := rfl
  have rn : allows e (.owned n) .read = true := rfl
  have rm : allows e (.owned m) .read = true := rfl
  simp [select, restoreBoth, check, cover, effect, ca, cb, sa, sb, spentN, spentM, rn, rm]

theorem restore_first_not_enough {e : Context} {a b : Cell}
    (left : Legal e a .consume) (right : Legal e b .consume)
    (n : Nat) :
    check (.seq (select .consume [0,1])
      (.seq (.step 0 (.store n)) (.step 1 .read))) e [a,b] = none := by
  have ca := (allows_iff e a .consume).mpr left
  have cb := (allows_iff e b .consume).mpr right
  have sa := can_store left n
  have rb := can_read right
  have spentN : allows e {phase := .spent} (.store n) = true := rfl
  have spentRead : allows e {phase := .spent} .read = false := rfl
  simp [select, check, cover, effect, ca, cb, sa, rb, spentN, spentRead]

end Strict.Movement
