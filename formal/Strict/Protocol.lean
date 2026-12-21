-- SPDX-License-Identifier: Apache-2.0
import Strict.Analysis

/-!
Optional linear resource policy on one designated root. Other roots continue
to use the general checker. Successful acquisition and close are explicit
effects. The policy certifies finite exits, not eventual termination.
-/
namespace Strict.Protocol

private def tracked (root i : Nat) (a : Op) : Bool :=
  i != root || a == .acquire || a == .read || a == .close

def profile (root : Nat) : Cmd → Bool
  | .skip => true
  | .step i a => tracked root i a
  | .seq a b | .fork a b => profile root a && profile root b
  | .loop _ a | .grant _ a => profile root a

private def allowed (root : Nat) : Frame → Bool
  | .step _ i a => tracked root i a
  | .grant _ _ => true

private theorem respects {e : Context} {p : Cmd} {xs : List Frame} {root : Nat}
    (path : Path e p xs) (fit : profile root p = true) :
    ∀ f ∈ xs, allowed root f = true := by
  induction path with
  | skip | exit => simp
  | step => simpa [allowed, profile] using fit
  | left _ ih => exact ih (Bool.and_eq_true_iff.mp fit).1
  | right _ ih => exact ih (Bool.and_eq_true_iff.mp fit).2
  | seq _ _ ih₁ ih₂ =>
    obtain ⟨l,r⟩ := Bool.and_eq_true_iff.mp fit
    intro f mem
    exact (List.mem_append.mp mem).elim (ih₁ l _) (ih₂ r _)
  | more _ _ ih₁ ih₂ =>
    intro f mem
    exact (List.mem_append.mp mem).elim (ih₁ fit _) (ih₂ fit _)
  | grant _ ih =>
    intro f mem
    rcases List.mem_cons.mp mem with rfl | tail
    · rfl
    · exact ih fit f tail

def phaseAt (w : World) (root : Nat) : Option Phase := w[root]?.map Cell.phase

/-- The postcondition rejects a forgotten close on *any* predecessor. -/
def checkClosed (root : Nat) (p : Cmd) (e : Context) (w : World) : Bool :=
  profile root p && phaseAt w root == some .empty &&
    match check p e w with
    | none => false
    | some out => out.all fun z => phaseAt z root == some .retired

inductive Edge where
  | acquire | close
  deriving DecidableEq

def Edge.op : Edge → Op
  | .acquire => .acquire
  | .close => .close

private def hit (root : Nat) (k : Edge) (i : Nat) (a : Op) : Nat :=
  if i = root ∧ a = k.op then 1 else 0

def count (root : Nat) (k : Edge) : List Frame → Nat
  | [] => 0
  | .step _ i a :: tail => hit root k i a + count root k tail
  | .grant _ _ :: tail => count root k tail

private def seen (w : World) (root : Nat) (k : Edge) : Nat :=
  match phaseAt w root with
  | some .retired => 1
  | some .live => if k = .acquire then 1 else 0
  | _ => 0

private theorem account_step {e : Context} {root i : Nat} {a : Op} {w : World} {c : Cell}
    (get : w[i]? = some c) (pre : Legal e c a) (fit : tracked root i a = true) (k : Edge) :
    seen (w.set i (effect c a)) root k = seen w root k + hit root k i a := by
  by_cases h : i = root
  · subst root
    obtain ⟨bound, _⟩ := List.getElem?_eq_some_iff.mp get
    simp [tracked] at fit
    rcases fit with (rfl | rfl) | rfl <;>
      cases k <;> simp [Legal] at pre <;>
      simp [seen, phaseAt, List.getElem?_set_self bound, get, effect, Cell.owned,
        pre.1, hit, Edge.op]
  · simp [seen, phaseAt, List.getElem?_set_ne h, hit, h]

private theorem account {root : Nat} {w z : World} {xs : List Frame} (safe : Safe w xs z)
    (fit : ∀ f ∈ xs, allowed root f = true) (k : Edge) :
    seen z root k = seen w root k + count root k xs := by
  induction safe with
  | done => simp [count]
  | step _ get pre _ ih =>
    have step := account_step (root := root) get pre (fit _ List.mem_cons_self) k
    rw [ih (fun _ h => fit _ (List.mem_cons_of_mem _ h)), step, count, Nat.add_assoc]
  | grant _ _ ih => exact ih (fun _ h => fit _ (List.mem_cons_of_mem _ h))

/-- Every finite exit has exactly one acquisition and one close. Legal
preconditions enforce ordering and exclude reads outside that lifetime. -/
theorem exactly_once {e : Context} {p : Cmd} {xs : List Frame} {root : Nat} {w : World}
    (valid : WellFormed w) (ok : checkClosed root p e w = true) (path : Path e p xs) :
    (∃ z, Safe w xs z ∧ phaseAt z root = some .retired) ∧
      count root .acquire xs = 1 ∧ count root .close xs = 1 := by
  cases run : check p e w with
  | none => simp [checkClosed, run] at ok
  | some out =>
    simp [checkClosed, run, List.all_eq_true] at ok
    obtain ⟨⟨fit, entry⟩, post⟩ := ok
    obtain ⟨z, mem, safe⟩ := sound path valid run
    have exit := post z mem
    have once (k : Edge) : count root k xs = 1 := by
      have h := account safe (respects path fit) k
      simpa [seen, entry, exit] using h.symm
    exact ⟨⟨z, safe, exit⟩, once .acquire, once .close⟩

end Strict.Protocol
