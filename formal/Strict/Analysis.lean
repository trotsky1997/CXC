-- SPDX-License-Identifier: Apache-2.0
import Strict.Core

namespace Strict

abbrev World := List Cell

def WellFormed (w : World) : Prop := ∀ (i : Nat) (c : Cell), w[i]? = some c → c.Valid

theorem fresh (n : Nat) : WellFormed (List.replicate n {}) := by
  intro i c h
  rw [List.getElem?_replicate] at h
  split at h
  · cases h
    simp [Cell.Valid, Cell.Idle]
  · contradiction

theorem update {w : World} {i : Nat} {c : Cell}
    (valid : WellFormed w) (v : c.Valid) : WellFormed (w.set i c) := by
  intro j d h
  rw [List.getElem?_set] at h
  split at h
  · split at h
    · cases h
      exact v
    · contradiction
  · exact valid _ _ h

/-- An externally supplied loop invariant is a finite set of possible worlds.
The evaluator ignores it. The checker verifies entry and closure. -/
inductive Cmd where
  | skip
  | step (root : Nat) (op : Op)
  | seq (first second : Cmd)
  | fork (left right : Cmd)
  | grant (kind : Cap) (body : Cmd)
  | loop (header : List World) (body : Cmd)
  deriving Repr

inductive Frame where
  | step (ctx : Context) (root : Nat) (op : Op)
  | grant (ctx : Context) (kind : Cap)
  deriving Repr, DecidableEq

/-- All finite syntactic executions, independent of dataflow checks.
A branch can take either arm. A loop can choose any finite iteration count. -/
inductive Path : Context → Cmd → List Frame → Prop where
  | skip {e} : Path e .skip []
  | step {e i op} : Path e (.step i op) [.step e i op]
  | seq {e a b xs ys} : Path e a xs → Path e b ys → Path e (.seq a b) (xs ++ ys)
  | left {e a b xs} : Path e a xs → Path e (.fork a b) xs
  | right {e a b ys} : Path e b ys → Path e (.fork a b) ys
  | grant {e k b xs} : Path (e.push k) b xs → Path e (.grant k b) (.grant e k :: xs)
  | exit {e header body} : Path e (.loop header body) []
  | more {e header body xs ys} : Path e body xs → Path e (.loop header body) ys →
      Path e (.loop header body) (xs ++ ys)

/-- Every step is defined, meets its precondition, and preserves the invariant.
This relation mentions neither the executable checker nor its output. -/
inductive Safe : World → List Frame → World → Prop where
  | done {w} : WellFormed w → Safe w [] w
  | step {w xs z e i a c} : WellFormed w → w[i]? = some c → Legal e c a →
      Safe (w.set i (effect c a)) xs z → Safe w (.step e i a :: xs) z
  | grant {w xs z e k} : e.mode = .strict → Safe w xs z → Safe w (.grant e k :: xs) z

theorem Safe.post {w z : World} {xs : List Frame} (h : Safe w xs z) : WellFormed z := by
  induction h with
  | done v => exact v
  | step | grant => assumption

theorem Safe.append {w m z : World} {xs ys : List Frame}
    (h : Safe w xs m) (t : Safe m ys z) : Safe w (xs ++ ys) z := by
  induction h with
  | done => exact t
  | step v h ok _ ih => exact .step v h ok (ih t)
  | grant ok _ ih => exact .grant ok (ih t)

/-- Fail the entire composition if any predecessor fails. -/
def cover (f : World → Option (List World)) : List World → Option (List World)
  | [] => some []
  | s :: ss => match f s, cover f ss with
    | some a, some b => some (a ++ b)
    | _, _ => none

theorem cover_mem {f : World → Option (List World)} {ss ts : List World} {s : World}
    (ok : cover f ss = some ts) (mem : s ∈ ss) :
    ∃ us, f s = some us ∧ ∀ u ∈ us, u ∈ ts := by
  induction ss generalizing ts with
  | nil => contradiction
  | cons w ws ih =>
    simp only [cover] at ok
    cases hw : f w <;> simp [hw] at ok
    cases rest : cover f ws <;> simp [rest] at ok
    subst ts
    rcases List.mem_cons.mp mem with rfl | tail
    · exact ⟨_, hw, fun _ h => List.mem_append_left _ h⟩
    · obtain ⟨us, good, incl⟩ := ih rest tail
      exact ⟨us, good, fun _ h => List.mem_append_right _ (incl _ h)⟩

/-- An exact disjunction at fork joins. No paths are discarded on failure. -/
def check : Cmd → Context → World → Option (List World)
  | .skip, _, w => some [w]
  | .step i a, e, w =>
    match w[i]? with
    | none => none
    | some c => if allows e c a then some [w.set i (effect c a)] else none
  | .seq a b, e, w => (check a e w).bind (cover (check b e))
  | .fork a b, e, w =>
    match check a e w, check b e w with
    | some l, some r => some (l ++ r)
    | _, _ => none
  | .grant k body, e, w =>
    if e.mode = .strict then check body (e.push k) w else none
  | .loop header body, e, w =>
    if w ∈ header then
      match cover (check body e) header with
      | none => none
      | some post => if post.all (fun s => header.contains s) then some header else none
    else none

private theorem loop_iff {e : Context} {w : World} {header out : List World} {body : Cmd} :
    check (.loop header body) e w = some out ↔
      w ∈ header ∧ ∃ post, cover (check body e) header = some post ∧
        (∀ s ∈ post, s ∈ header) ∧ header = out := by
  by_cases h : w ∈ header
  · cases result : cover (check body e) header <;>
      simp [check, h, result, List.all_eq_true]
  · simp [check, h]

/-- Every path has a legal run ending in the computed set, including every
finite loop unrolling. Acceptance is conditional on the stated initial facts. -/
theorem sound {e : Context} {p : Cmd} {xs : List Frame} (path : Path e p xs)
    {w : World} {out : List World} (valid : WellFormed w) (ok : check p e w = some out) :
    ∃ z ∈ out, Safe w xs z := by
  induction path generalizing w out with
  | skip =>
    simp [check] at ok
    subst out
    exact ⟨_, List.mem_singleton_self _, .done valid⟩
  | @step e i op =>
    cases h : w[i]? with
    | none => simp [check, h] at ok
    | some c =>
      by_cases pass : allows e c op = true
      · simp [check, h, pass] at ok
        subst out
        have pre := (allows_iff e c op).mp pass
        have v := update (i := i) valid (preserves (valid i c h) pre)
        exact ⟨_, List.mem_singleton_self _, .step valid h pre (.done v)⟩
      · simp [check, h, pass] at ok
  | seq _ _ ih₁ ih₂ =>
    obtain ⟨mid, first, second⟩ := Option.bind_eq_some_iff.mp ok
    obtain ⟨m, mem, left⟩ := ih₁ valid first
    obtain ⟨us, good, incl⟩ := cover_mem second mem
    obtain ⟨z, hz, right⟩ := ih₂ left.post good
    exact ⟨z, incl z hz, left.append right⟩
  | @left e a b _ _ ih =>
    cases l : check a e w <;> cases r : check b e w <;> simp [check, l, r] at ok
    subst out
    obtain ⟨z, hz, safe⟩ := ih valid l
    exact ⟨z, List.mem_append_left _ hz, safe⟩
  | @right e a b _ _ ih =>
    cases l : check a e w <;> cases r : check b e w <;> simp [check, l, r] at ok
    subst out
    obtain ⟨z, hz, safe⟩ := ih valid r
    exact ⟨z, List.mem_append_right _ hz, safe⟩
  | @grant e k b _ _ ih =>
    by_cases h : e.mode = .strict
    · simp [check, h] at ok
      obtain ⟨z, hz, safe⟩ := ih valid ok
      exact ⟨z, hz, .grant h safe⟩
    · simp [check, h] at ok
  | exit =>
    obtain ⟨mem, _, _, _, rfl⟩ := loop_iff.mp ok
    exact ⟨w, mem, .done valid⟩
  | more _ _ ih₁ ih₂ =>
    obtain ⟨mem, post, closed, subset, rfl⟩ := loop_iff.mp ok
    obtain ⟨us, good, incl⟩ := cover_mem closed mem
    obtain ⟨m, hm, left⟩ := ih₁ valid good
    have next := loop_iff.mpr ⟨subset _ (incl _ hm), post, closed, subset, rfl⟩
    obtain ⟨z, hz, right⟩ := ih₂ left.post next
    exact ⟨z, hz, left.append right⟩

end Strict
