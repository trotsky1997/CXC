-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
Visible unknown calls and C++ cleanup edges. A root is a canonical slot
or an owner's generation. Distinct slot identifiers must denote disjoint
storage. A summary must include every slot and generation the real call
can change. GCC extraction and library contracts are external premises.

A generation is an abstract lifetime token. Destruction, replacement or
invalidation must not reuse a token while a lease on it is still live.
-/
namespace Strict.Effects

abbrev Root := Nat

structure Cell where
  present : Bool
  generation : Nat
  deriving DecidableEq, Repr

structure Evidence where
  tag : Option Bool := none
  lease : Option Nat := none
  deriving DecidableEq, Repr

abbrev Heap := Root → Cell
abbrev Facts := Root → Evidence

def Valid (h : Heap) (s : Facts) : Prop :=
  ∀ r, (∀ b, (s r).tag = some b → (h r).present = b) ∧
       (∀ g, (s r).lease = some g → (h r).generation = g)

/-- Only the contents of roots covered by a summary may change. -/
def Frame (writes : List Root) (before after : Heap) : Prop :=
  ∀ r, r ∉ writes → after r = before r

def revoke (writes : List Root) (s : Facts) : Facts :=
  fun r => if r ∈ writes then {} else s r

theorem revoke_valid {h h' : Heap} {s : Facts} {writes : List Root}
    (valid : Valid h s) (changed : Frame writes h h') :
    Valid h' (revoke writes s) := by
  intro r
  by_cases hit : r ∈ writes
  · simp [revoke, hit]
  · simpa [revoke, hit, changed r hit] using valid r

theorem may_alias {xs ys : List Root} {h h' : Heap}
    (cover : ∀ r, r ∈ xs → r ∈ ys) (step : Frame xs h h') : Frame ys h h' := by
  intro r absent
  exact step r fun member => absent (cover r member)

theorem sibling {writes : List Root} (s : Facts) {r : Root} (other : r ∉ writes) :
    revoke writes s r = s r := by simp [revoke, other]

private def agree {α : Type} [DecidableEq α] (x y : Option α) : Option α :=
  if x = y then x else none

/-- The compiler's merge keeps only facts on which both routes agree. -/
def join (s t : Facts) : Facts := fun r =>
  ⟨agree (s r).tag (t r).tag, agree (s r).lease (t r).lease⟩

theorem join_valid {h : Heap} {s t : Facts} (route : Valid h s ∨ Valid h t) :
    Valid h (join s t) := by
  intro r
  constructor
  · intro b known
    simp [join, agree] at known
    rcases route with a | a
    · exact (a r).1 b known.2
    · exact (a r).1 b (known.1.symm.trans known.2)
  · intro g known
    simp [join, agree] at known
    rcases route with a | a
    · exact (a r).2 g known.2
    · exact (a r).2 g (known.1.symm.trans known.2)

inductive Exit where
  | normal | leaveLoop | continueLoop | returning | raised
  deriving DecidableEq, Repr

inductive Program where
  | exit (kind : Exit)
  | call (writes : List Root) (canThrow : Bool)
  | seq (left right : Program)
  | choice (left right : Program)
  | scope (body : Program) (writes : List Root) (ehOnly canThrow : Bool)
  | handle (body handler : Program)

/-- A completed cleanup preserves the incoming exit. A throwing cleanup
can replace an ordinary exit. Throwing during unwinding has no successor
in this model. -/
inductive Cleanup (writes : List Root) (ehOnly canThrow : Bool) :
    Exit → Heap → Exit → Heap → Prop where
  | done {k : Exit} {h h' : Heap} : (ehOnly = false ∨ k = .raised) →
      Frame writes h h' → Cleanup writes ehOnly canThrow k h k h'
  | skip {k : Exit} {h : Heap} : ehOnly = true → k ≠ .raised →
      Cleanup writes ehOnly canThrow k h k h
  | raises {k : Exit} {h h' : Heap} : ehOnly = false → canThrow = true →
      k ≠ .raised → Frame writes h h' → Cleanup writes ehOnly canThrow k h .raised h'

/-- Concrete execution. A call may mutate its arguments before throwing.
A local handler consumes only the exceptional exits of its body. -/
inductive Run : Program → Heap → Exit → Heap → Prop where
  | exit {h : Heap} {k : Exit} : Run (.exit k) h k h
  | success {writes : List Root} {throws : Bool} {h h' : Heap} :
      Frame writes h h' → Run (.call writes throws) h .normal h'
  | failure {writes : List Root} {h h' : Heap} :
      Frame writes h h' → Run (.call writes true) h .raised h'
  | seq {p q : Program} {a b c : Heap} {k : Exit} :
      Run p a .normal b → Run q b k c → Run (.seq p q) a k c
  | stop {p q : Program} {a b : Heap} {k : Exit} :
      Run p a k b → k ≠ .normal → Run (.seq p q) a k b
  | left {p q : Program} {a b : Heap} {k : Exit} :
      Run p a k b → Run (.choice p q) a k b
  | right {p q : Program} {a b : Heap} {k : Exit} :
      Run q a k b → Run (.choice p q) a k b
  | scope {p : Program} {writes : List Root} {eh throws : Bool}
      {a b c : Heap} {k j : Exit} : Run p a k b → Cleanup writes eh throws k b j c →
      Run (.scope p writes eh throws) a j c
  | handle {p q : Program} {a b c : Heap} {k : Exit} :
      Run p a .raised b → Run q b k c → Run (.handle p q) a k c
  | pass {p q : Program} {a b : Heap} {k : Exit} :
      Run p a k b → k ≠ .raised → Run (.handle p q) a k b

abbrev Path := Exit × Facts

def finish (writes : List Root) (ehOnly canThrow : Bool) (p : Path) : List Path :=
  if ehOnly && p.1 != .raised then [p]
  else
    let out := revoke writes p.2
    (p.1, out) :: (if canThrow && p.1 != .raised then [(.raised, out)] else [])

def analyze : Program → Facts → List Path
  | .exit k, s => [(k,s)]
  | .call w t, s => (.normal, revoke w s) :: (if t then [(.raised, revoke w s)] else [])
  | .choice p q, s => analyze p s ++ analyze q s
  | .seq p q, s =>
    (analyze p s).flatMap fun path =>
      if path.1 == .normal then analyze q path.2 else [path]
  | .scope p w eh t, s => (analyze p s).flatMap (finish w eh t)
  | .handle p q, s =>
    (analyze p s).flatMap fun path =>
      if path.1 == .raised then analyze q path.2 else [path]

theorem finish_valid {writes : List Root} {eh t : Bool} {a b : Heap}
    {k j : Exit} {s : Facts} (step : Cleanup writes eh t k a j b) (start : Valid a s) :
    ∃ u, (j,u) ∈ finish writes eh t (k,s) ∧ Valid b u := by
  cases step with
  | done active frame =>
    refine ⟨_, ?_, revoke_valid start frame⟩
    rcases active with h | h <;> simp [finish, h]
  | skip active ordinary =>
    exact ⟨s, by simp [finish, active, ordinary], start⟩
  | raises active throws ordinary frame =>
    exact ⟨_, by simp [finish, active, throws, ordinary], revoke_valid start frame⟩

theorem sound {p : Program} {a b : Heap} {k : Exit} {s : Facts}
    (run : Run p a k b) (start : Valid a s) :
    ∃ u, (k,u) ∈ analyze p s ∧ Valid b u := by
  induction run generalizing s with
  | exit => exact ⟨s, by simp [analyze], start⟩
  | success frame => exact ⟨_, by simp [analyze], revoke_valid start frame⟩
  | failure frame => exact ⟨_, by simp [analyze], revoke_valid start frame⟩
  | seq _ _ first second =>
    obtain ⟨t, member, valid⟩ := first start
    obtain ⟨u, next, good⟩ := second valid
    refine ⟨u, ?_, good⟩
    rw [analyze, List.mem_flatMap]
    exact ⟨_, member, by simpa using next⟩
  | stop _ other first =>
    obtain ⟨t, member, valid⟩ := first start
    refine ⟨t, ?_, valid⟩
    rw [analyze, List.mem_flatMap]
    exact ⟨_, member, by simp [other]⟩
  | left _ ih =>
    obtain ⟨t, member, valid⟩ := ih start
    exact ⟨t, by simp [analyze, member], valid⟩
  | right _ ih =>
    obtain ⟨t, member, valid⟩ := ih start
    exact ⟨t, by simp [analyze, member], valid⟩
  | scope _ cleanup ih =>
    obtain ⟨t, member, valid⟩ := ih start
    obtain ⟨u, next, good⟩ := finish_valid cleanup valid
    refine ⟨u, ?_, good⟩
    rw [analyze, List.mem_flatMap]
    exact ⟨_, member, next⟩
  | handle _ _ first second =>
    obtain ⟨t, member, valid⟩ := first start
    obtain ⟨u, next, good⟩ := second valid
    refine ⟨u, ?_, good⟩
    rw [analyze, List.mem_flatMap]
    exact ⟨_, member, by simpa using next⟩
  | pass _ other first =>
    obtain ⟨t, member, valid⟩ := first start
    refine ⟨t, ?_, valid⟩
    rw [analyze, List.mem_flatMap]
    exact ⟨_, member, by simp [other]⟩

inductive Claim where
  | tag (present : Bool)
  | lease (generation : Nat)

def permits (paths : List Path) (k : Exit) (r : Root) (claim : Claim) : Bool :=
  paths.all fun (kind, s) =>
    if k != kind then true else
    match claim with
    | .tag b => (s r).tag == some b
    | .lease g => (s r).lease == some g

def Holds (h : Heap) (r : Root) : Claim → Prop
  | .tag b => (h r).present = b
  | .lease g => (h r).generation = g

theorem authorized {p : Program} {a b : Heap} {k : Exit} {s : Facts}
    {r : Root} {claim : Claim} (run : Run p a k b) (start : Valid a s)
    (accept : permits (analyze p s) k r claim = true) : Holds b r claim := by
  obtain ⟨u, member, good⟩ := sound run start
  have selected := (List.all_eq_true.mp accept) (k,u) member
  cases claim with
  | tag x => exact (good r).1 x (by simpa using selected)
  | lease n => exact (good r).2 n (by simpa using selected)

-- A guard clears root 0 on the exception that reaches the outer handler.
-- Its live sibling at root 1 remains untouched.
def initial : Heap := fun _ => ⟨true, 7⟩
def checked : Facts := fun _ => ⟨some true, some 7⟩
def cleared : Heap := fun r => if r == 0 then ⟨false, 8⟩ else initial r
def exampleProgram : Program :=
  .handle (.scope (.exit .raised) [0] false false) (.exit .normal)
def skipCleanup : Program := .handle (.exit .raised) (.exit .normal)

theorem cleanup_counterexample :
    Valid initial checked ∧ Run exampleProgram initial .normal cleared ∧
    permits (analyze skipCleanup checked) .normal 0 (.lease 7) = true ∧
    ¬ Holds cleared 0 (.lease 7) ∧ ¬ Holds cleared 0 (.tag true) ∧
    permits (analyze exampleProgram checked) .normal 0 (.lease 7) = false ∧
    permits (analyze exampleProgram checked) .normal 0 (.tag true) = false ∧
    permits (analyze exampleProgram checked) .normal 1 (.tag true) = true := by
  have frame : Frame [0] initial cleared := by
    intro r other
    have ne : r ≠ 0 := fun eq => other (List.mem_singleton.mpr eq)
    exact if_neg (fun hit => ne (eq_of_beq hit))
  have valid : Valid initial checked := by
    intro r
    exact ⟨fun _ e => Option.some.inj e, fun _ e => Option.some.inj e⟩
  exact ⟨valid, .handle (.scope .exit (.done (Or.inl rfl) frame)) .exit,
    by decide, (by decide : (8 : Nat) ≠ 7), (by decide : false ≠ true),
    by decide, by decide, by decide⟩

end Strict.Effects
