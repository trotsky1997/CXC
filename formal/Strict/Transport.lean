-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
A callback's possible lifetime obligations are summarized by the deepest
captured scope. A stored bound of zero means no captured loan. A concrete
scope numbered n is encoded by a bound of at least n + 1. The scope order
models a nested lexical stack, not two unrelated scopes of equal depth.

Inputs are typed, decayed task values. A scalar copy or a function pointer
contributes no loan. A data pointer or reference wrapper contributes a loan.
A closure can carry snapshots of erased callbacks, including other closures.
The frontend must supply all relevant fields, captures and assignments.
-/
namespace Strict.Transport

abbrev Slot := Nat
abbrev Env := Slot → List Nat
abbrev Bounds := Slot → Nat

def Covers (bound : Nat) (loans : List Nat) : Prop := ∀ d ∈ loans, d < bound
def Valid (s : Env) (b : Bounds) : Prop := ∀ i, Covers (b i) (s i)

theorem widen {k m : Nat} {xs : List Nat}
    (small : Covers k xs) (larger : k ≤ m) : Covers m xs :=
  fun d member => Nat.lt_of_lt_of_le (small d member) larger

theorem combine {k m : Nat} {xs ys : List Nat}
    (a : Covers k xs) (b : Covers m ys) : Covers (max k m) (xs ++ ys) := by
  intro d member
  rcases List.mem_append.mp member with hx | hy
  · exact widen a (Nat.le_max_left k m) d hx
  · exact widen b (Nat.le_max_right k m) d hy

inductive Payload where
  | owned
  | loan (depth : Nat)
  | copy (slot : Slot)
  | bundle (first second : Payload)
  | choose (left right : Payload)
  deriving Repr

/-- A bundle contains all the obligations of both fields. A choice
evaluates just one of its alternatives. -/
inductive Load (s : Env) : Payload → List Nat → Prop where
  | owned : Load s .owned []
  | loan {d : Nat} : Load s (.loan d) [d]
  | copy {i : Slot} : Load s (.copy i) (s i)
  | bundle {a b : Payload} {xs ys : List Nat} :
      Load s a xs → Load s b ys → Load s (.bundle a b) (xs ++ ys)
  | left {a b : Payload} {xs : List Nat} : Load s a xs → Load s (.choose a b) xs
  | right {a b : Payload} {ys : List Nat} : Load s b ys → Load s (.choose a b) ys

def inspect (b : Bounds) : Payload → Nat
  | .owned => 0
  | .loan d => d + 1
  | .copy i => b i
  | .bundle a c | .choose a c => max (inspect b a) (inspect b c)

theorem captures {s : Env} {b : Bounds} {p : Payload} {loans : List Nat}
    (valid : Valid s b) (read : Load s p loans) : Covers (inspect b p) loans := by
  induction read with
  | owned => simp [Covers]
  | loan => simp [Covers, inspect]
  | copy => exact valid _
  | bundle _ _ first second => exact combine first second
  | left _ ih => exact widen ih (Nat.le_max_left _ _)
  | right _ ih => exact widen ih (Nat.le_max_right _ _)

inductive Program where
  | save (dst : Slot) (attach : Bool) (p : Payload)
  | seq (first second : Program)
  | branch (left right : Program)
  | skip
  deriving Repr

def store (s : Env) (i : Slot) (attach : Bool) (xs : List Nat) : Env :=
  fun j => if j = i then (if attach then s j ++ xs else xs) else s j

inductive Run : Program → Env → Env → Prop where
  | save {s : Env} {i : Slot} {attach : Bool} {p : Payload} {xs : List Nat} :
      Load s p xs → Run (.save i attach p) s (store s i attach xs)
  | seq {p q : Program} {a b c : Env} :
      Run p a b → Run q b c → Run (.seq p q) a c
  | left {p q : Program} {a b : Env} : Run p a b → Run (.branch p q) a b
  | right {p q : Program} {a b : Env} : Run q a b → Run (.branch p q) a b
  | skip {s : Env} : Run .skip s s

def analyze : Program → Bounds → Bounds
  | .skip, b => b
  | .save i attach p, b => fun j =>
      if j = i then (if attach then max (b j) (inspect b p) else inspect b p) else b j
  | .seq p q, b => analyze q (analyze p b)
  | .branch p q, b => fun j => max (analyze p b j) (analyze q b j)

theorem sound {p : Program} {s t : Env} {b : Bounds}
    (run : Run p s t) (valid : Valid s b) : Valid t (analyze p b) := by
  induction run generalizing b with
  | @save _ i attach _ _ read =>
    intro j
    by_cases eq : j = i
    · subst j
      cases attach
      · simpa [analyze, store] using captures valid read
      · simpa [analyze, store] using combine (valid i) (captures valid read)
    · simpa [analyze, store, eq] using valid j
  | seq _ _ first second => exact second (first valid)
  | left _ ih => exact fun j => widen (ih valid j) (Nat.le_max_left _ _)
  | right _ ih => exact fun j => widen (ih valid j) (Nat.le_max_right _ _)
  | skip => exact valid

inductive Destination where
  | caller
  | task (concurrencyGrant : Bool)
  | slot (depth : Nat)
  deriving Repr

def allow (bound : Nat) : Destination → Bool
  | .caller => bound == 0
  | .task grant => grant || bound == 0
  | .slot d => decide (bound ≤ d + 1)

def Authorized (loans : List Nat) : Destination → Prop
  | .caller => loans = []
  | .task grant => grant = true ∨ loans = []
  | .slot d => ∀ source ∈ loans, source ≤ d

private theorem none_captured {xs : List Nat} (h : Covers 0 xs) : xs = [] := by
  cases xs with
  | nil => rfl
  | cons a rest => exact False.elim (Nat.not_lt_zero a (h a (by simp)))

/-- Every represented execution respects the target lifetime. Only a
task transfer can use a concurrency grant. A return still requires that
the captured obligation list is empty. -/
theorem authorized {p : Program} {s t : Env} {b : Bounds} {v : Payload}
    {xs : List Nat} {target : Destination}
    (valid : Valid s b) (run : Run p s t) (read : Load t v xs)
    (ok : allow (inspect (analyze p b) v) target = true) :
    Authorized xs target := by
  have cover := captures (sound run valid) read
  cases target with
  | caller =>
    simp [allow] at ok
    rw [ok] at cover
    exact none_captured cover
  | task grant =>
    simp [allow] at ok
    rcases ok with permission | free
    · exact .inl permission
    · rw [free] at cover
      exact .inr (none_captured cover)
  | slot depth =>
    simp [allow] at ok
    intro d member
    exact Nat.le_of_lt_succ (widen cover ok d member)

def snapshot : Program :=
  .seq (.save 1 false (.bundle .owned (.copy 0))) (.save 0 false .owned)

def start : Env := fun i => if i = 0 then [0] else []
def before : Bounds := fun i => if i = 0 then 1 else 0

/-- Looking up the source at send time ignores the earlier copy. -/
theorem cleared_source :
    Valid start before ∧
    (∃ t, Run snapshot start t ∧ t 0 = [] ∧ t 1 = [0]) ∧
    allow (analyze snapshot before 0) (.task false) = true ∧
    allow (analyze snapshot before 1) (.task false) = false ∧
    allow (analyze snapshot before 1) (.task true) = true ∧
    allow (analyze snapshot before 1) .caller = false := by
  refine ⟨?_, ?_, rfl, rfl, rfl, rfl⟩
  · intro i
    by_cases eq : i = 0 <;> simp [Covers, start, before, eq]
  · exact ⟨_, .seq (.save (.bundle .owned .copy)) (.save .owned), rfl, rfl⟩

end Strict.Transport
