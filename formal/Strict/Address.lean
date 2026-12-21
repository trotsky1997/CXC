-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
Model the optional extra C++ constant fold for comparing a known address
with null. A weak symbol can be absent. Two strong symbols can denote the
same object. The hosted ABI assumption is only that an address classified
as strong resolves to a non-null value. The compiler must justify this
classification and validate any pointer conversions before applying it.
-/
namespace Strict.Address

structure Site where
  safety : Bool
  hosted : Bool
  retainChecks : Bool
  manifest : Bool
  deriving Repr

inductive Operand where
  | null
  | strong (symbol : Nat)
  | weak (symbol : Nat)
  | unknown (slot : Nat)
  | failed
  deriving Repr

/-- A semantic location can include zero as a valid identifier. A null
pointer is distinct from every location. -/
inductive Pointer where
  | null
  | location (id : Nat)
  deriving Repr, DecidableEq

structure World where
  link : Nat → Nat
  optional : Nat → Option Nat
  read : Nat → Pointer

/-- Invalid evaluation has no value. An absent weak declaration instead
has a value, the null pointer. -/
def eval (w : World) : Operand → Option Pointer
  | .null => some .null
  | .strong s => some (.location (w.link s))
  | .weak s => some ((w.optional s).elim .null Pointer.location)
  | .unknown i => some (w.read i)
  | .failed => none

def compareAt (w : World) (equal : Bool) (a b : Operand) : Option Bool := do
  let x ← eval w a
  let y ← eval w b
  return if equal then x == y else x != y

def enabled (s : Site) : Bool :=
  s.safety && s.hosted && s.retainChecks && s.manifest

/-- None delegates the original expression to the base evaluator. -/
def fold (s : Site) (equal : Bool) (a b : Operand) : Option Bool :=
  if enabled s then
    match a, b with
    | .strong _, .null | .null, .strong _ => some (!equal)
    | _, _ => none
  else none

theorem sound {s : Site} {equal out : Bool} {a b : Operand}
    (done : fold s equal a b = some out) (w : World) :
    compareAt w equal a b = some out := by
  unfold fold at done
  split at done
  · split at done
    · injection done with h
      subst out
      cases equal <;> rfl
    · injection done with h
      subst out
      cases equal <;> rfl
    · contradiction
  · contradiction

theorem fallback {s : Site}
    (inactive : s.safety = false ∨ s.hosted = false ∨ s.retainChecks = false ∨
      s.manifest = false) (equal : Bool) (a b : Operand) :
    fold s equal a b = none := by
  rcases inactive with h | h | h | h <;> simp [fold, enabled, h]

theorem failed_operand (s : Site) (equal : Bool) (a : Operand) :
    fold s equal .failed a = none ∧ fold s equal a .failed = none := by
  cases a <;> simp [fold]

private def witness (p : Option Nat) : World :=
  ⟨id, fun _ => p, fun _ => .null⟩

/-- No constant answer is valid for both possible links of a weak
declaration, even when the language context requires a constant. -/
theorem weak_counterexample (k : Nat) (equal : Bool) :
    ¬ ∃ out, ∀ w, compareAt w equal (.weak k) .null = some out := by
  rintro ⟨out, answer⟩
  have differs := (answer (witness none)).trans (answer (witness (some 0))).symm
  cases equal
  · exact Bool.false_ne_true (Option.some.inj differs)
  · exact Bool.false_ne_true (Option.some.inj differs.symm)

theorem weak_delegates (k : Nat) (s : Site) (equal : Bool) :
    fold s equal (.weak k) .null = none := by
  cases h : fold s equal (.weak k) .null with
  | none => rfl
  | some b => exact False.elim (weak_counterexample k equal ⟨b, sound h⟩)

#guard fold ⟨true,true,true,true⟩ false .null (.strong 1) == some true
#guard fold ⟨true,true,true,true⟩ true (.strong 1) .null == some false
#guard fold ⟨true,true,true,true⟩ false (.weak 1) .null == none
#guard fold ⟨true,true,true,false⟩ false (.strong 1) .null == none

end Strict.Address
