-- SPDX-License-Identifier: Apache-2.0
import Strict.Boundaries

/-! Small executable witnesses against plausible but insufficient policies. -/
namespace Strict.Counterexamples

def strict : Context := {mode := .strict}

def empty : World := [{}]
def owned : World := [.owned 1]

def maybeInit : Cmd := .fork (.step 0 (.store 1)) .skip

def weakJoin : Bool :=
  match check maybeInit strict empty with
  | none => false
  | some after => after.any fun w => (check (.step 0 .read) strict w).isSome

theorem weak_join_accepts : weakJoin = true := by decide

theorem uninitialized_path : ∀ z, ¬ Safe empty [.step strict 0 .read] z := by
  intro z h
  cases h with
  | step _ get pre _ =>
    simp [empty] at get
    subst_vars
    simp [Legal] at pre

theorem corrected_join_rejects :
    check (.seq maybeInit (.step 0 .read)) strict empty = none :=
  reject_bad_path (.seq (.right .skip) .step) (fresh 1) uninitialized_path

/-- A body that consumes an owner can run once. A second iteration is illegal. -/
def consume : Cmd := .step 0 .consume

theorem weak_one_iteration_accepts :
    (check consume strict owned).isSome = true := by decide

theorem repeated_consume : ∀ z, ¬ Safe owned
    [.step strict 0 .consume, .step strict 0 .consume] z := by
  intro z h
  cases h with
  | step _ get _ rest =>
    simp [owned] at get
    subst_vars
    cases rest with
    | step _ get pre _ =>
      simp [owned, effect] at get
      subst_vars
      simp [Legal] at pre

theorem owned_valid : WellFormed owned := by
  intro i c h
  cases i <;> simp [owned] at h
  subst_vars
  simp [Cell.owned, Cell.Valid, Cell.Idle]

theorem corrected_loop_rejects (header : List World) :
    check (.loop header consume) strict owned = none :=
  reject_bad_path (.more .step (.more .step .exit)) owned_valid repeated_consume

/-- An upper endpoint equal to the extent is outside the half-open range. -/
theorem weak_index_counterexample (n : Nat) :
    (n : Int) ≤ n ∧ allows strict (.owned n) (.index n n) = false := by
  simp [allows, Cell.owned]

/-- Checking that *some* grant exists would accept a mismatched operation. -/
theorem weak_grant_counterexample :
    (strict.push .ffi).grants ≠ [] ∧
    check (.grant .ffi (.step 0 (.raw .pointer_deref))) strict owned = none := by
  decide

end Strict.Counterexamples
