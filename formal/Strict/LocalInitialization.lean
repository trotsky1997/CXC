-- SPDX-License-Identifier: Apache-2.0
import Strict.Validator

/-!
Local whole-object initialization across distinct canonical roots.
A store to one root cannot establish readability at another. This
existing model uses whole-object cells, not byte or field initialization.
-/
namespace Strict

theorem other_store_cannot_initialize {e : Context} {w : World}
    {target written : Nat} {c : Cell} (n : Nat)
    (get : w[target]? = some c) (distinct : written ≠ target)
    (unready : c.phase ≠ .live) :
    check (.seq (.step written (.store n)) (.step target .read)) e w = none := by
  cases hit : w[written]? with
  | none => simp [check, hit]
  | some old =>
    by_cases pass : allows e old (.store n) = true
    · have unchanged : (w.set written (effect old (.store n)))[target]? = some c := by
        rw [List.getElem?_set_ne distinct, get]
      have readFail : allows e c .read = false := by simp [allows, unready]
      simp [check, hit, pass, cover, unchanged, readFail]
    · simp [check, hit, pass]

theorem same_store_initializes {e : Context} {w : World} {target : Nat}
    {c : Cell} (n : Nat) (get : w[target]? = some c)
    (legal : Legal e c (.store n)) :
    check (.seq (.step target (.store n)) (.step target .read)) e w =
      some [w.set target (.owned n)] := by
  have pass := (allows_iff e c (.store n)).mpr legal
  obtain ⟨bound, _⟩ := List.getElem?_eq_some_iff.mp get
  have readPass : allows e (.owned n) .read = true := rfl
  simp [check, get, pass, cover, effect, readPass,
    List.getElem?_set_self bound, List.set_set]

end Strict
