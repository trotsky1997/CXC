-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
A view value is described by its possible storage origins. A local view
slot can change independently of the storage it names. `letView` evaluates
its first expression before updating the slot seen by its continuation.
`fields` may project either of the two fields of an aggregate, even when
the compiler initializes them separately. `choose` evaluates only one arm.

The frontend must supply complete roots and selected call effects. A
`promote` is a successful SDK constant evaluation whose result has static
storage. A view into a closure's storage must include that storage among
its roots. An empty closure has no such field. All modeled origins stay
valid until the return edge. Expiration before the edge and mutations of
the owners are separate obligations.
-/
namespace Strict.Storage

inductive Origin where
  | fixed
  | caller
  | owned (id : Nat)
  | temporary (id : Nat)
  deriving Repr, DecidableEq

inductive Expr where
  | root (origin : Origin)
  | current
  | choose (left right : Expr)
  | fields (first second : Expr)
  | letView (rhs body : Expr)
  | promote (input : Expr)
  | access (granted : Bool) (input : Expr)
  deriving Repr

/-- Concrete evaluation. The trace records actual access decisions
observed during evaluation, including those with denied grants. -/
inductive Eval : Expr → Origin → Origin → List Bool → Prop where
  | root {o r : Origin} : Eval (.root r) o r []
  | current {o : Origin} : Eval .current o o []
  | left {x y : Expr} {o r : Origin} {t : List Bool} :
      Eval x o r t → Eval (.choose x y) o r t
  | right {x y : Expr} {o r : Origin} {t : List Bool} :
      Eval y o r t → Eval (.choose x y) o r t
  | fields {x y : Expr} {o a b r : Origin} {t u : List Bool} :
      Eval x o a t → Eval y o b u → (r = a ∨ r = b) →
      Eval (.fields x y) o r (t ++ u)
  | letView {x y : Expr} {o a r : Origin} {t u : List Bool} :
      Eval x o a t → Eval y a r u → Eval (.letView x y) o r (t ++ u)
  | promote {x : Expr} {o r : Origin} {t : List Bool} :
      Eval x o r t → Eval (.promote x) o .fixed t
  | access {x : Expr} {o r : Origin} {g : Bool} {t : List Bool} :
      Eval x o r t → Eval (.access g x) o r (g :: t)

structure Summary where
  origins : List Origin
  checked : Bool
  deriving Repr, DecidableEq

def union (x y : Summary) : Summary :=
  ⟨x.origins ++ y.origins, x.checked && y.checked⟩

/-- A static promotion cuts the link to the argument's storage while
preserving the obligation to check evaluation of that argument. -/
def analyze : Expr → List Origin → Summary
  | .root r, _ => ⟨[r], true⟩
  | .current, old => ⟨old, true⟩
  | .choose x y, old | .fields x y, old => union (analyze x old) (analyze y old)
  | .letView x y, old =>
      let rhs := analyze x old
      let body := analyze y rhs.origins
      ⟨body.origins, rhs.checked && body.checked⟩
  | .promote x, old => ⟨[.fixed], (analyze x old).checked⟩
  | .access g x, old =>
      let arg := analyze x old
      ⟨arg.origins, g && arg.checked⟩

def outlives : Origin → Bool
  | .fixed | .caller => true
  | .owned _ | .temporary _ => false

def permit (s : Summary) : Bool := s.checked && s.origins.all outlives

def Authorized (trace : List Bool) : Prop := ∀ g ∈ trace, g = true

private theorem combine {t u : List Bool} (h : Authorized t) (k : Authorized u) :
    Authorized (t ++ u) := by
  intro g member
  exact (List.mem_append.mp member).elim (h g) (k g)

theorem covers {x : Expr} {o r : Origin} {t : List Bool} {old : List Origin}
    (step : Eval x o r t) (start : o ∈ old) :
    r ∈ (analyze x old).origins ∧ ((analyze x old).checked = true → Authorized t) := by
  induction step generalizing old with
  | root => simp [analyze, Authorized]
  | current => simp [analyze, start, Authorized]
  | left _ ih =>
    obtain ⟨mem, valid⟩ := ih start
    simp only [analyze, union, List.mem_append, Bool.and_eq_true]
    exact ⟨.inl mem, fun ok => valid ok.1⟩
  | right _ ih =>
    obtain ⟨mem, valid⟩ := ih start
    simp only [analyze, union, List.mem_append, Bool.and_eq_true]
    exact ⟨.inr mem, fun ok => valid ok.2⟩
  | fields _ _ projection first second =>
    obtain ⟨a, va⟩ := first start
    obtain ⟨b, vb⟩ := second start
    simp only [analyze, union, List.mem_append, Bool.and_eq_true]
    refine ⟨?_, fun ok => combine (va ok.1) (vb ok.2)⟩
    rcases projection with rfl | rfl
    · exact .inl a
    · exact .inr b
  | letView _ _ rhs body =>
    obtain ⟨a, va⟩ := rhs start
    obtain ⟨b, vb⟩ := body a
    simp only [analyze, Bool.and_eq_true]
    exact ⟨b, fun ok => combine (va ok.1) (vb ok.2)⟩
  | promote _ ih =>
    exact ⟨by simp [analyze], (ih start).2⟩
  | access _ ih =>
    obtain ⟨mem, valid⟩ := ih start
    simp only [analyze, Bool.and_eq_true]
    refine ⟨mem, ?_⟩
    intro ok g member
    rcases List.mem_cons.mp member with eq | later
    · exact eq.trans ok.1
    · exact valid ok.2 g later

theorem safe_return {x : Expr} {o r : Origin} {t : List Bool} {old : List Origin}
    (allowed : permit (analyze x old) = true)
    (step : Eval x o r t) (start : o ∈ old) :
    (r = .fixed ∨ r = .caller) ∧ Authorized t := by
  obtain ⟨member, grants⟩ := covers step start
  simp only [permit, Bool.and_eq_true] at allowed
  obtain ⟨checked, all⟩ := allowed
  have live := List.all_eq_true.mp all r member
  refine ⟨?_, grants checked⟩
  cases r <;> simp [outlives] at live ⊢

theorem self_rebind (old : List Origin) :
    analyze (.letView .current .current) old = ⟨old, true⟩ := rfl

theorem replace (old : List Origin) (r : Origin) :
    analyze (.letView (.root r) .current) old = ⟨[r], true⟩ := rfl

/-- A non-owning callable refers to an object as well as any storage
borrowed by its fields. Either can be the source needed by an invocation. -/
def boundView (target : Origin) (payload : Expr) : Expr := .fields (.root target) payload

theorem binding_lifetime (target : Origin) (payload : Expr) (old : List Origin) :
    permit (analyze (boundView target payload) old) =
      (outlives target && permit (analyze payload old)) := by
  cases known : (analyze payload old).checked <;> simp [boundView, permit, analyze, union, known]

/-- A safe capture does not extend the lifetime of the closure itself. -/
theorem local_target :
    permit (analyze (.root .caller) [.caller]) = true ∧
    Eval (boundView (.owned 0) (.root .caller)) .caller (.owned 0) [] ∧
    permit (analyze (boundView (.owned 0) (.root .caller)) [.caller]) = false :=
  ⟨rfl, .fields .root .root (.inl rfl), rfl⟩

def splitField : Expr := .fields (.root .fixed) (.root (.owned 0))

/-- A candidate that ignores the split field of a folded initializer can
allow a projection whose storage dies at the return. -/
def firstOnly (x : Expr) (old : List Origin) : Summary :=
  match x with
  | .fields first _ => analyze first old
  | other => analyze other old

theorem split_escape :
    permit (firstOnly splitField [.caller]) = true ∧
    Eval splitField .caller (.owned 0) [] ∧
    permit (analyze splitField [.caller]) = false := by
  exact ⟨rfl, .fields .root .root (.inr rfl), rfl⟩

theorem promotion_checks_input (x : Expr) (old : List Origin) :
    permit (analyze (.promote x) old) = (analyze x old).checked := by
  simp [permit, analyze, outlives]

example : permit (analyze (.promote (.access false .current)) [.owned 0]) = false := rfl
example : permit (analyze (.promote .current) [.temporary 1]) = true := rfl
example : permit (analyze (.letView (.access false .current) (.root .fixed)) [.caller]) =
    false := rfl

end Strict.Storage
