-- SPDX-License-Identifier: Apache-2.0
import Strict.Validator

/-! Lowering obligations for single-value transfers. Multiple candidate
roots represent alternative bindings. The frontend supplies resolved facts. -/
namespace Strict.Movement

inductive Formal where
  | observer | copy | constRvalue | mutableRvalue
  deriving Repr, DecidableEq

structure Argument where
  selected : Formal
  nontrivialMove : Bool
  slot : Nat
  payload : Nat
  deriving Repr, DecidableEq

def classify (arg : Argument) : Op :=
  if arg.slot == arg.payload && arg.selected == .mutableRvalue && arg.nontrivialMove
  then .consume else .read

theorem consumes_iff (a : Argument) :
    classify a = .consume ↔
      a.slot = a.payload ∧ a.selected = .mutableRvalue ∧ a.nontrivialMove = true := by
  have h : (a.slot == a.payload && a.selected == .mutableRvalue && a.nontrivialMove) = true ↔
      a.slot = a.payload ∧ a.selected = .mutableRvalue ∧ a.nontrivialMove = true := by
    simp only [Bool.and_eq_true, beq_iff_eq, and_assoc]
  unfold classify
  split
  · rename_i pass
    exact ⟨fun _ => h.mp pass, fun _ => rfl⟩
  · rename_i fail
    exact ⟨fun err => by contradiction, fun ok => False.elim (fail (h.mpr ok))⟩

example : classify ⟨.mutableRvalue, true, 1, 2⟩ = .read := by decide
example : classify ⟨.mutableRvalue, true, 2, 2⟩ = .consume := by decide
example : classify ⟨.constRvalue, true, 1, 1⟩ = .read := by decide

/-- An operation on a conditional reference executes on one possible root. -/
def select (op : Op) : List Nat → Cmd
  | [] => .skip
  | [i] => .step i op
  | i :: j :: tail => .fork (.step i op) (select op (j :: tail))

theorem selected_path {roots : List Nat} {i : Nat} (mem : i ∈ roots)
    (e : Context) (op : Op) : Path e (select op roots) [.step e i op] := by
  induction roots with
  | nil => contradiction
  | cons j tail ih =>
    cases tail with
    | nil =>
      simp at mem
      subst j
      exact .step
    | cons k ks =>
      rcases List.mem_cons.mp mem with rfl | later
      · exact .left .step
      · exact .right (ih later)

/-- Reading *any* possible source immediately after a consuming transfer is
rejected, independently of root order, initial state and the selected mode. -/
theorem may_consume_rejects_read {roots : List Nat} {i : Nat} (mem : i ∈ roots)
    (m : Mode) (w : World) :
    validate (.seq (select .consume roots) (.step i .read)) m w = false := by
  apply Bool.eq_false_iff.mpr
  intro ok
  obtain ⟨z, safe, _⟩ := validated ok (.seq (selected_path mem _ _) .step)
  cases safe with
  | step _ get _ rest =>
    obtain ⟨bound, _⟩ := List.getElem?_eq_some_iff.mp get
    cases rest with
    | step _ second pre _ =>
      rw [List.getElem?_set_self bound] at second
      cases second
      exact consumed_unreadable _ _ pre

theorem copy_preserves {w : World} {i : Nat} {c : Cell} {e : Context}
    (get : w[i]? = some c) (ok : Legal e c .read) :
    check (select .read [i]) e w = some [w] := by
  have pass := (allows_iff e c .read).mpr ok
  obtain ⟨bound, eq⟩ := List.getElem?_eq_some_iff.mp get
  have unchanged : w.set i c = w := eq ▸ List.set_getElem_self bound
  simp [select, check, get, pass, effect, unchanged]

/-- A whole-object write to the same unique root restores readability. -/
theorem restore_unique {w : World} {i : Nat} {c : Cell} {e : Context} (n : Nat)
    (get : w[i]? = some c) (ok : Legal e c .consume) :
    check (.seq (select .consume [i]) (.seq (.step i (.store n)) (.step i .read))) e w =
      some [w.set i (.owned n)] := by
  have pass := (allows_iff e c .consume).mpr ok
  obtain ⟨bound, _⟩ := List.getElem?_eq_some_iff.mp get
  have write : allows e {phase := .spent} (.store n) = true := rfl
  have read : allows e (.owned n) .read = true := rfl
  simp [select, check, get, pass, effect, cover, List.set_set, List.getElem?_set_self bound,
    write, read]

end Strict.Movement
