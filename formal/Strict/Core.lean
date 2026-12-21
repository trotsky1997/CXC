-- SPDX-License-Identifier: Apache-2.0
import Strict.Numeric

/-!
Local, sequential effects. A cell denotes a canonical storage root. A loan is
identified by a pair (root, slot). New bindings reuse slots only after killing
the old binding and all aliases. See docs/strict-proof.md for lowering duties.
-/
namespace Strict

inductive Mode where
  | strict | verified
  deriving Repr, DecidableEq

inductive Cap where
  | pointer_deref | ffi
  deriving Repr, DecidableEq

structure Context where
  mode : Mode
  grants : List Cap := []
  deriving Repr, DecidableEq

def Context.push (e : Context) (k : Cap) : Context :=
  {e with grants := k :: e.grants}

inductive Phase where
  | empty | live | spent | retired
  deriving Repr, DecidableEq

structure Cell where
  phase : Phase := .empty
  extent : Nat := 0
  readers : List Nat := []
  writer : Option Nat := none
  deriving Repr, DecidableEq

def Cell.owned (n : Nat) : Cell := {phase := .live, extent := n}

def Cell.Idle (c : Cell) : Prop := c.readers = [] ∧ c.writer = none

/-- The lifetime and exclusivity invariant. -/
def Cell.Valid (c : Cell) : Prop :=
  c.readers.Nodup ∧ (c.writer ≠ none → c.readers = []) ∧
  (c.phase ≠ .live → c.Idle)

inductive Op where
  | acquire                 -- successful acquisition into a fresh handle
  | close                   -- protocol close, not ordinary scope exit
  | store (size : Nat)      -- whole-object assignment or reinitialization
  | read
  | consume                 -- actual transfer to a sink, not an xvalue cast
  | retire                  -- lifetime ends, even for a moved-from object
  | resize (size : Nat)     -- potential invalidation of all current loans
  | share (slot : Nat)
  | claim (slot : Nat)
  | via (slot : Nat)
  | edit (slot : Nat)
  | endShare (slot : Nat)
  | endClaim (slot : Nat)
  | index (lo hi : Int)     -- inclusive interval of possible signed indices
  | numeric (expr : Numeric)
  | raw (kind : Cap)        -- opaque, audited read with no tracked side effects
  deriving Repr, DecidableEq

/-- Meaning of a static interval certificate, quantified over runtime values. -/
def InBounds (n : Nat) (lo hi : Int) : Prop :=
  lo ≤ hi ∧ ∀ i : Int, lo ≤ i → i ≤ hi → 0 ≤ i ∧ i < (n : Int)

/-- Declarative preconditions. A grant discharges only the named boundary. -/
def Legal (e : Context) (c : Cell) : Op → Prop
  | .acquire => c.phase = .empty ∧ c.Idle
  | .store _ => c.phase ≠ .retired ∧ c.Idle
  | .read => c.phase = .live ∧ c.writer = none
  | .close | .consume | .resize _ => c.phase = .live ∧ c.Idle
  | .retire => c.phase ≠ .retired ∧ c.Idle
  | .share i => c.phase = .live ∧ c.writer = none ∧ i ∉ c.readers
  | .claim _ => c.phase = .live ∧ c.Idle
  | .via i => c.phase = .live ∧ (i ∈ c.readers ∨ c.writer = some i)
  | .edit i => c.phase = .live ∧ c.writer = some i
  | .endShare i => i ∈ c.readers
  | .endClaim i => c.writer = some i
  | .index lo hi => c.phase = .live ∧ c.writer = none ∧ InBounds c.extent lo hi
  | .numeric n => c.phase = .live ∧ c.writer = none ∧ n.Safe
  | .raw k => c.phase = .live ∧ c.writer = none ∧ e.mode = .strict ∧ k ∈ e.grants

/-- Unchecked transition. It is defined even on ill-formed input. -/
def effect (c : Cell) : Op → Cell
  | .acquire => .owned 1
  | .store n | .resize n => .owned n
  | .consume => {phase := .spent}
  | .close | .retire => {phase := .retired}
  | .share i => {c with readers := i :: c.readers}
  | .claim i => {c with writer := some i}
  | .endShare i => {c with readers := c.readers.erase i}
  | .endClaim _ => {c with writer := none}
  | _ => c

private def free (c : Cell) : Bool := c.writer.isNone && c.readers.isEmpty

/-- Executable guard. Two endpoint comparisons replace universal quantification. -/
def allows (e : Context) (c : Cell) : Op → Bool
  | .acquire => c.phase == .empty && free c
  | .store _ | .retire => c.phase != .retired && free c
  | .read => c.phase == .live && c.writer.isNone
  | .close | .consume | .resize _ | .claim _ => c.phase == .live && free c
  | .share i => c.phase == .live && c.writer.isNone && !(c.readers.contains i)
  | .via i => c.phase == .live && (c.readers.contains i || c.writer == some i)
  | .edit i => c.phase == .live && c.writer == some i
  | .endShare i => c.readers.contains i
  | .endClaim i => c.writer == some i
  | .index lo hi =>
    c.phase == .live && c.writer.isNone && decide (0 ≤ lo ∧ lo ≤ hi ∧ hi < (c.extent : Int))
  | .numeric n => c.phase == .live && c.writer.isNone && n.check
  | .raw k => c.phase == .live && c.writer.isNone && e.mode == .strict && e.grants.contains k

theorem endpoints (n : Nat) (lo hi : Int) :
    InBounds n lo hi ↔ 0 ≤ lo ∧ lo ≤ hi ∧ hi < (n : Int) := by
  constructor
  · intro ⟨ordered, all⟩
    exact ⟨(all lo (Int.le_refl _) ordered).1, ordered, (all hi ordered (Int.le_refl _)).2⟩
  · intro ⟨lower, ordered, upper⟩
    exact ⟨ordered, fun _ l h => ⟨Int.le_trans lower l, Int.lt_of_le_of_lt h upper⟩⟩

theorem allows_iff (e : Context) (c : Cell) (a : Op) :
    allows e c a = true ↔ Legal e c a := by
  cases a <;> simp [allows, free, Legal, Cell.Idle, endpoints, Numeric.check_iff,
    and_assoc, and_left_comm, and_comm]

theorem preserves {e : Context} {c : Cell} {a : Op}
    (valid : c.Valid) (ok : Legal e c a) : (effect c a).Valid := by
  obtain ⟨distinct, exclusive, lifetime⟩ := valid
  cases a with
  | share i =>
    obtain ⟨live, freeWriter, fresh⟩ := ok
    simp [effect, Cell.Valid, live, freeWriter, fresh, distinct]
  | claim i =>
    obtain ⟨live, quiet, _⟩ := ok
    simp [effect, Cell.Valid, live, quiet]
  | endShare i =>
    refine ⟨distinct.erase i, fun h => ?_, fun h => ?_⟩
    · simp [effect, exclusive h]
    · obtain ⟨noReaders, noWriter⟩ := lifetime h
      simp [Cell.Idle, effect, noReaders, noWriter]
  | endClaim i =>
    refine ⟨distinct, by simp [effect], fun h => ?_⟩
    exact ⟨(lifetime h).1, rfl⟩
  | acquire | close | store | consume | retire | resize => simp [effect, Cell.owned, Cell.Valid, Cell.Idle]
  | read | via | edit | index | numeric | raw => exact ⟨distinct, exclusive, lifetime⟩

theorem live_loan_blocks_invalidation {e : Context} {c : Cell}
    (active : ¬ c.Idle) (n : Nat) :
    ¬ Legal e c .consume ∧ ¬ Legal e c .retire ∧
    ¬ Legal e c (.store n) ∧ ¬ Legal e c (.resize n) := by
  simp [Legal, active]

theorem consumed_unreadable (e : Context) (c : Cell) :
    ¬ Legal e (effect c .consume) .read := by
  simp [Legal, effect]

theorem raw_requires_grant {e : Context} {c : Cell} {k : Cap}
    (ok : Legal e c (.raw k)) : e.mode = .strict ∧ k ∈ e.grants :=
  ok.2.2

theorem actual_index_safe {e : Context} {c : Cell} {lo hi : Int}
    (ok : Legal e c (.index lo hi)) {i : Int} (l : lo ≤ i) (h : i ≤ hi) :
    0 ≤ i ∧ i < (c.extent : Int) :=
  ok.2.2.2 i l h

end Strict
