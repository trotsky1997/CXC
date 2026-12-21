-- SPDX-License-Identifier: Apache-2.0
import Strict.Analysis

namespace Strict

def Frame.ctx : Frame → Context
  | .step e _ _ | .grant e _ => e

def Frame.Authorized : Frame → Prop
  | .step e _ (.raw k) => e.mode = .strict ∧ k ∈ e.grants
  | .grant e _ => e.mode = .strict
  | _ => True

def Frame.Boundary : Frame → Prop
  | .step _ _ (.raw _) | .grant _ _ => True
  | _ => False

theorem Path.mode {e : Context} {p : Cmd} {xs : List Frame} (path : Path e p xs) :
    ∀ f ∈ xs, f.ctx.mode = e.mode := by
  induction path with
  | skip | exit => simp
  | step => simp [Frame.ctx]
  | left | right => assumption
  | seq _ _ ih₁ ih₂ | more _ _ ih₁ ih₂ =>
    intro f mem
    exact (List.mem_append.mp mem).elim (ih₁ _) (ih₂ _)
  | grant _ ih =>
    intro f mem
    rcases List.mem_cons.mp mem with rfl | inBody
    · rfl
    · exact ih _ inBody

theorem Safe.authorized {w z : World} {xs : List Frame} (safe : Safe w xs z) :
    ∀ f ∈ xs, f.Authorized := by
  induction safe with
  | done => simp
  | @step w xs z e i op c _ _ pre _ ih =>
    intro f mem
    rcases List.mem_cons.mp mem with rfl | later
    · cases op <;> first | exact raw_requires_grant pre | trivial
    · exact ih _ later
  | grant ok _ ih =>
    intro f mem
    rcases List.mem_cons.mp mem with rfl | later
    · exact ok
    · exact ih _ later

theorem verified_closed {e : Context} {p : Cmd} {xs : List Frame} {w : World} {out : List World}
    (mode : e.mode = .verified) (path : Path e p xs)
    (valid : WellFormed w) (ok : check p e w = some out) :
    ∀ f ∈ xs, ¬ f.Boundary := by
  obtain ⟨_, _, safe⟩ := sound path valid ok
  intro f mem external
  have auth := safe.authorized f mem
  have cur := (path.mode f mem).trans mode
  cases f with
  | grant => simp [Frame.ctx, Frame.Authorized] at cur auth; simp [cur] at auth
  | step _ _ op =>
    cases op <;> simp [Frame.Boundary, Frame.ctx, Frame.Authorized] at external cur auth
    simp [cur] at auth

/-- Rejection is mandatory whenever one syntactic path cannot meet the contract.
The converse does not follow, e.g. a loop certificate can be incomplete. -/
theorem reject_bad_path {e : Context} {p : Cmd} {xs : List Frame} {w : World}
    (path : Path e p xs) (valid : WellFormed w) (bad : ∀ z, ¬ Safe w xs z) :
    check p e w = none := by
  cases ok : check p e w with
  | none => rfl
  | some _ =>
    obtain ⟨z, _, safe⟩ := sound path valid ok
    exact False.elim (bad z safe)

end Strict
