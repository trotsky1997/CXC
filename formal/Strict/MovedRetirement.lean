-- SPDX-License-Identifier: Apache-2.0
import Strict.Validator

/-!
Abstract lifetime end of a legally consumed owner. The existing Core
model separates retire (scope lifetime end) from close (explicit live
resource protocol). No user-defined destructor body or cleanup extraction
is represented by these checker theorems.
-/
namespace Strict

theorem moved_owner_can_retire {e : Context} {w : World} {i : Nat} {c : Cell}
    (get : w[i]? = some c) (pre : Legal e c .consume) :
    check (.seq (.step i .consume) (.step i .retire)) e w =
      some [w.set i {phase := .retired}] := by
  have consumePass := (allows_iff e c .consume).mpr pre
  obtain ⟨bound, _⟩ := List.getElem?_eq_some_iff.mp get
  have retirePass : allows e {phase := .spent} .retire = true := rfl
  simp [check, cover, get, consumePass, effect, retirePass,
    List.getElem?_set_self bound, List.set_set]

theorem moved_owner_cannot_protocol_close {e : Context} {w : World} {i : Nat} {c : Cell}
    (get : w[i]? = some c) (pre : Legal e c .consume) :
    check (.seq (.step i .consume) (.step i .close)) e w = none := by
  have consumePass := (allows_iff e c .consume).mpr pre
  obtain ⟨bound, _⟩ := List.getElem?_eq_some_iff.mp get
  have closeFail : allows e {phase := .spent} .close = false := rfl
  simp [check, cover, get, consumePass, effect, closeFail,
    List.getElem?_set_self bound]

theorem moved_retirement_no_reopen (e : Context) (c : Cell) (n : Nat) :
    let retired := effect (effect c .consume) .retire
    ¬ Legal e retired .read ∧ ¬ Legal e retired (.store n) ∧
    ¬ Legal e retired .acquire ∧ ¬ Legal e retired .retire := by
  simp [Legal, effect]

end Strict
