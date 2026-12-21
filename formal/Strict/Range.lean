-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
A range-for uses a hidden begin cursor. For a live fixed-size range or
the standard initializer-list representation the two iterators delimit
one sequence. A user-defined begin/end pair need not have that property.
This file separates compiler evidence from an operational model of the
generated loop. The model assumes body execution preserves the range.
-/
namespace Strict.Range

inductive Origin where
  | builtinArray | initList | stdArray | custom
  deriving DecidableEq, Repr

inductive Operation where
  | dereference | preincrement | postincrement | decrement | offset | arrow
  deriving DecidableEq, Repr

/-- Semantic observations supplied by the front end. The two IDs denote
the operand declaration and the active loop's hidden begin declaration. -/
structure Evidence where
  origin : Origin
  operand : Nat
  beginId : Nat
  artificial : Bool
  sameLoop : Bool
  activeBlock : Bool
  matchingPointers : Bool
  deriving Repr

def allow (e : Evidence) (op : Operation) : Bool :=
  e.artificial && e.operand == e.beginId && e.sameLoop && e.activeBlock &&
  e.matchingPointers && e.origin != .custom &&
  (op == .dereference || op == .preincrement)

theorem allow_iff (e : Evidence) (op : Operation) :
    allow e op = true ↔ e.artificial = true ∧ e.operand = e.beginId ∧
      e.sameLoop = true ∧ e.activeBlock = true ∧ e.matchingPointers = true ∧
      e.origin ≠ .custom ∧ (op = .dereference ∨ op = .preincrement) := by
  simp [allow, and_assoc]

theorem no_user_access {e : Evidence} (h : e.artificial = false ∨ e.operand ≠ e.beginId)
    (op : Operation) : allow e op = false := by
  rcases h with h | h <;> simp [allow, h]

/-- Only the built-in and standard sources have an endpoint guarantee.
Liveness and a common backing allocation are premises of the abstraction.
A custom source makes no promise about its sentinel. -/
def Endpoint (source : Origin) (size limit : Nat) : Prop :=
  match source with
  | .builtinArray | .initList | .stdArray => limit = size
  | .custom => True

/-- A dynamic dereference must read a live element. A successful advance
may produce a one-past cursor. No operation is legal from one-past. -/
inductive Step (size : Nat) : Operation → Nat → Nat → Prop where
  | read {i : Nat} : i < size → Step size .dereference i i
  | advance {i : Nat} : i < size → Step size .preincrement i (i+1)

/-- The compiler-generated traversal, indexed by the initial position
and number of successful reads. An unrelated sentinel can make it stuck. -/
inductive Walk (size limit : Nat) : Nat → Nat → Prop where
  | stop : Walk size limit limit 0
  | more {i j k : Nat} : i ≠ limit → Step size .dereference i i →
      Step size .preincrement i j → Walk size limit j k → Walk size limit i (k+1)

theorem walk_exists (size i left : Nat) (balance : i + left = size) :
    Walk size size i left := by
  induction left generalizing i with
  | zero =>
    simp at balance
    subst i
    exact .stop
  | succ left ih =>
    exact .more (by omega) (.read (by omega)) (.advance (by omega)) (ih (i+1) (by omega))

theorem walk_count {size limit i count : Nat} (h : Walk size limit i count) :
    i + count = limit := by
  induction h with
  | stop => simp
  | more _ _ advance _ ih =>
    cases advance
    omega

/-- Under the endpoint and body assumptions, a recognized complete loop
can always perform the generated operations and reads exactly size elements. -/
theorem complete {e : Evidence} {size limit : Nat}
    (approved : allow e .dereference = true)
    (bound : Endpoint e.origin size limit) :
    allow e .preincrement = true ∧ Walk size limit 0 size ∧
      ∀ count, Walk size limit 0 count → count = size := by
  obtain ⟨a, id, scope, active, types, family, _⟩ := (allow_iff _ _).mp approved
  have endpoint : limit = size := by
    cases ho : e.origin <;> simp [ho, Endpoint] at family bound <;> assumption
  subst limit
  refine ⟨(allow_iff _ _).mpr ⟨a, id, scope, active, types, family, Or.inr rfl⟩,
    walk_exists size 0 size (by omega), ?_⟩
  intro count h
  simpa using walk_count h

/-- Even an authentic hidden cursor can refer to a custom raw range.
The first cursor already equals one-past, yet its sentinel differs. -/
def customCursor : Evidence := ⟨.custom, 7, 7, true, true, true, true⟩

def weak (e : Evidence) : Bool :=
  e.artificial && e.operand == e.beginId && e.sameLoop && e.activeBlock && e.matchingPointers

theorem weak_counterexample :
    weak customCursor = true ∧ Endpoint customCursor.origin 0 1 ∧
    (∀ count, ¬ Walk 0 1 0 count) ∧ allow customCursor .dereference = false := by
  refine ⟨by decide, trivial, ?_, by decide⟩
  intro count h
  cases h with
  | more _ read _ _ =>
    cases read
    omega

end Strict.Range
