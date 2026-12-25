-- SPDX-License-Identifier: Apache-2.0
import Std

/-! Value-only contract for compatible literal masked comparisons.
The optimizer must independently establish same SSA value, literal widths,
time of evaluation and the intersection/union connective. -/
namespace Strict.LowIRMaskedConjunction

-- Expected literals each fit in their own mask and agree on overlapping bits.
theorem merge_eq {w : Nat} (value a b p q : BitVec w)
    (hp : p &&& a = p) (hq : q &&& b = q)
    (agree : p &&& b = q &&& a) :
    (value &&& a = p ∧ value &&& b = q) ↔
      value &&& (a ||| b) = (p ||| q) := by
  constructor
  · intro h
    ext i hi
    have ha := BitVec.eq_of_getElem_eq_iff.mp h.1 i hi
    have hb := BitVec.eq_of_getElem_eq_iff.mp h.2 i hi
    simp only [BitVec.getElem_and, BitVec.getElem_or] at ha hb ⊢
    cases hv : value[i] <;> cases hma : a[i] <;> cases hmb : b[i] <;> simp_all
  · intro h
    constructor <;> ext i hi
    all_goals
      have ha := BitVec.eq_of_getElem_eq_iff.mp hp i hi
      have hb := BitVec.eq_of_getElem_eq_iff.mp hq i hi
      have hc := BitVec.eq_of_getElem_eq_iff.mp agree i hi
      have hd := BitVec.eq_of_getElem_eq_iff.mp h i hi
      simp only [BitVec.getElem_and, BitVec.getElem_or] at ha hb hc hd ⊢
      cases hv : value[i] <;> cases hma : a[i] <;> cases hmb : b[i] <;>
        cases hva : p[i] <;> cases hvb : q[i] <;> simp_all

theorem merge_ne {w : Nat} (value a b p q : BitVec w)
    (hp : p &&& a = p) (hq : q &&& b = q)
    (agree : p &&& b = q &&& a) :
    (value &&& a ≠ p ∨ value &&& b ≠ q) ↔
      value &&& (a ||| b) ≠ (p ||| q) := by
  constructor
  · intro h both
    have values := (merge_eq value a b p q hp hq agree).mpr both
    exact h.elim (fun ne => ne values.1) (fun ne => ne values.2)
  · intro h
    by_cases ha : value &&& a = p
    · by_cases hb : value &&& b = q
      · exact False.elim (h ((merge_eq value a b p q hp hq agree).mp ⟨ha, hb⟩))
      · exact Or.inr hb
    · exact Or.inl ha

end Strict.LowIRMaskedConjunction
