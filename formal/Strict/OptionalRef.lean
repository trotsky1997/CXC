-- SPDX-License-Identifier: Apache-2.0
import Std

/-!
A reference optional stores either no pointer or the address of an object.
The abstract state tracks the permitted scope depth of every possible
referent. Zero denotes storage allowed to escape to the caller. Larger
numbers denote successively shorter lexical lifetimes. Object identities
are used only by the concrete semantics.

The frontend must resolve aliases of the wrapper to one slot. A copy has
its own slot. An exchange first saves the old value in a distinct result
slot. This fragment assumes successful conversions and live referents.
A failed conversion that leaves the binding unchanged can be represented
by a separate skip edge. Mutation of owners is checked independently.
-/
namespace Strict.OptionalRef

abbrev Slot := Nat

structure Owner where
  id : Nat
  depth : Nat
  deriving Repr, DecidableEq

abbrev State := Slot → Option Owner
abbrev Summary := Slot → List (Option Nat)

inductive Program where
  | skip
  | set (dest : Slot) (value : Option Owner)
  | copy (dest source : Slot)
  | swap (a b : Slot)
  | seq (first second : Program)
  | choice (left right : Program)
  deriving Repr

inductive Run : Program → State → State → Prop where
  | skip {m : State} : Run .skip m m
  | set {m : State} {d : Slot} {v : Option Owner} :
      Run (.set d v) m (fun i => if i = d then v else m i)
  | copy {m : State} {d s : Slot} :
      Run (.copy d s) m (fun i => if i = d then m s else m i)
  | swap {m : State} {a b : Slot} :
      Run (.swap a b) m (fun i => if i = a then m b else if i = b then m a else m i)
  | seq {m n k : State} {p q : Program} :
      Run p m n → Run q n k → Run (.seq p q) m k
  | left {m n : State} {p q : Program} :
      Run p m n → Run (.choice p q) m n
  | right {m n : State} {p q : Program} :
      Run q m n → Run (.choice p q) m n

def analyze : Program → Summary → Summary
  | .skip, h => h
  | .set d v, h => fun i => if i = d then [v.map Owner.depth] else h i
  | .copy d s, h => fun i => if i = d then h s else h i
  | .swap a b, h => fun i => if i = b then h a else if i = a then h b else h i
  | .seq p q, h => analyze q (analyze p h)
  | .choice p q, h => fun i => analyze p h i ++ analyze q h i

def Covers (h : Summary) (m : State) : Prop :=
  ∀ i, (m i).map Owner.depth ∈ h i

theorem sound {p : Program} {m n : State} {h : Summary}
    (exec : Run p m n) (input : Covers h m) : Covers (analyze p h) n := by
  induction exec generalizing h with
  | skip => exact input
  | @set m d v =>
    intro i
    by_cases same : i = d
    · simp [analyze, same]
    · simpa [analyze, same] using input i
  | @copy m d s =>
    intro i
    by_cases same : i = d
    · simpa [analyze, same] using input s
    · simpa [analyze, same] using input i
  | @swap m a b =>
    intro i
    by_cases first : i = a
    · by_cases second : i = b
      · subst a b
        simpa [analyze] using input i
      · subst a
        simpa [analyze, second] using input b
    · by_cases second : i = b
      · subst b
        simpa [analyze, first] using input a
      · simpa [analyze, first, second] using input i
  | seq _ _ first second => exact second (first input)
  | left _ left => exact fun i => List.mem_append_left _ (left input i)
  | right _ right => exact fun i => List.mem_append_right _ (right input i)

def mayStore (dest : Nat) (h : List (Option Nat)) : Bool :=
  h.all fun d => d.elim true (fun v => decide (v ≤ dest))

def mayRead (h : List (Option Nat)) : Bool := h.all Option.isSome

theorem lifetime {p : Program} {m n : State} {h : Summary}
    {d i : Nat} {v : Owner}
    (exec : Run p m n) (input : Covers h m) (check : mayStore d (analyze p h i))
    (value : n i = some v) : v.depth ≤ d := by
  have bound := List.all_eq_true.mp check _ (sound exec input i)
  simpa [value] using bound

theorem engaged {p : Program} {m n : State} {h : Summary} {i : Slot}
    (exec : Run p m n) (input : Covers h m) (check : mayRead (analyze p h i)) :
    ∃ v, n i = some v := by
  have bound := List.all_eq_true.mp check _ (sound exec input i)
  cases value : n i with
  | none => simp [value] at bound
  | some v => exact ⟨v, rfl⟩

def exchange (result dest : Slot) (rhs : Option Owner) : Program :=
  .seq (.copy result dest) (.set dest rhs)

theorem exchange_snapshot (h : Summary) (result dest : Slot) (rhs : Option Owner)
    (fresh : result ≠ dest) :
    analyze (exchange result dest rhs) h result = h dest ∧
    analyze (exchange result dest rhs) h dest = [rhs.map Owner.depth] := by
  simp [exchange, analyze, fresh]

def outside : Owner := ⟨1, 0⟩
def inside : Owner := ⟨2, 1⟩
def initial : Summary := fun _ => [some 0]

/-- Keeping the constructor's source after emplace admits a local return. -/
theorem stale_origin :
    let p := Program.set 0 (some inside)
    mayStore 0 (initial 0) = true ∧ mayStore 0 (analyze p initial 0) = false ∧
    ∃ m n, Covers initial m ∧ Run p m n ∧ n 0 = some inside := by
  refine ⟨rfl, rfl, fun _ => some outside, _, ?_, Run.set, rfl⟩
  intro i
  simp [initial, outside]

#guard mayStore 0 (analyze (.set 0 none) initial 0)
#guard !mayRead (analyze (.set 0 none) initial 0)
#guard !mayStore 0 (analyze (.choice .skip (.set 0 (some inside))) initial 0)
#guard mayStore 0 (analyze (exchange 1 0 (some inside)) initial 1)

/-!
The compiler can track a record's borrowed fields as one set of possible
origins. A field update then retains all old origins, since another field
may still refer to one of them. Whole independent slots can still replace
their old summary. Grouped lifetimes are distinct from field engagement,
which may use a separate, more precise analysis.
-/
structure Layout where
  group : Slot → Slot
  whole : Slot → Bool
  distinct : ∀ i j, whole i = true → group j = group i → j = i

def expand (l : Layout) (h : Summary) : Summary := fun i => h (l.group i)

def update (l : Layout) (h : Summary) (i : Slot) (incoming : List (Option Nat)) :
    Summary := fun k =>
  if k = l.group i then (if l.whole i then [] else h k) ++ incoming else h k

theorem update_covers (l : Layout) {m : State} {h : Summary} (i : Slot)
    (newValue : Option Owner) {incoming : List (Option Nat)}
    (input : Covers (expand l h) m) (supplied : newValue.map Owner.depth ∈ incoming) :
    Covers (expand l (update l h i incoming)) (fun j => if j = i then newValue else m j) := by
  intro j
  by_cases same : j = i
  · subst j
    simp [expand, update, supplied]
  · simp only [if_neg same]
    have old := input j
    by_cases shared : l.group j = l.group i
    · have part : l.whole i = false :=
        Bool.eq_false_iff.mpr fun full => same (l.distinct i j full shared)
      simp only [expand] at old
      simp only [expand, update, if_pos shared, part, Bool.false_eq_true, if_false]
      exact List.mem_append_left _ old
    · simpa [expand, update, shared] using old

def swapGroups (l : Layout) (h : Summary) (a b : Slot) : Summary :=
  update l (update l h a (expand l h b)) b (expand l h a)

theorem swap_groups_covers (l : Layout) {m n : State} {h : Summary} {a b : Slot}
    (exec : Run (.swap a b) m n) (input : Covers (expand l h) m) :
    Covers (expand l (swapGroups l h a b)) n := by
  cases exec
  have first := update_covers l a (m b) input (input b)
  have both := update_covers l b (m a) first (input a)
  intro j
  by_cases equal : a = b
  · subst b
    simpa [swapGroups] using both j
  · by_cases left : j = a
    · subst j
      simpa [swapGroups, equal] using both a
    · simpa [swapGroups, left] using both j

/-- Dropping a record's prior roots on a field write loses a sibling. -/
theorem forgotten_sibling :
    let old := [some inside.depth, some outside.depth]
    let fresh := [some outside.depth]
    mayStore 0 fresh = true ∧ mayStore 0 (old ++ fresh) = false := by decide

/-!
Call effects take a set of eligible inputs after argument evaluation.
A verified setter uses the selected argument only. An opaque write can
leave the binding unchanged, clear it, or retain one of its inputs.
The frontend must supply every candidate, including reachable owners of
borrowed arguments. The model rules out unrepresented external storage.
-/
inductive Effect where
  | clear
  | replace
  | unknown
  deriving Repr, DecidableEq

inductive Call : Effect → Option Owner → List (Option Owner) → Option Owner → Prop where
  | clear {old args} : Call .clear old args none
  | replace {old args v} : v ∈ args → Call .replace old args v
  | preserve {old args} : Call .unknown old args old
  | reset {old args} : Call .unknown old args none
  | retain {old args v} : v ∈ args → Call .unknown old args v

def afterCall (effect : Effect) (old args : List (Option Nat)) : List (Option Nat) :=
  match effect with
  | .clear => [none]
  | .replace => args
  | .unknown => none :: old ++ args

theorem call_covers (l : Layout) {m : State} {h : Summary} (i : Slot)
    {kind : Effect} {arguments : List (Option Owner)} {newValue : Option Owner}
    {roots : List (Option Nat)}
    (exec : Call kind (m i) arguments newValue)
    (input : Covers (expand l h) m)
    (visible : ∀ v ∈ arguments, v.map Owner.depth ∈ roots) :
    Covers (expand l (update l h i (afterCall kind (expand l h i) roots)))
      (fun j => if j = i then newValue else m j) := by
  refine update_covers l i newValue input ?_
  cases exec with
  | clear => simp [afterCall]
  | replace arg => exact visible _ arg
  | preserve => simp [afterCall, input i]
  | reset => simp [afterCall]
  | retain arg => simp [afterCall, visible _ arg]

/-- An unknown call may clear an engaged optional without receiving any
    other borrowed inputs. Refine the alternatives only on a fresh guard. -/
def onPresence (roots : List (Option Nat)) := roots.filter Option.isSome

theorem call_engaged (l : Layout) {m : State} {h : Summary} (i : Slot)
    {kind : Effect} {arguments : List (Option Owner)} {newValue : Option Owner}
    {roots : List (Option Nat)}
    (exec : Call kind (m i) arguments newValue)
    (input : Covers (expand l h) m)
    (visible : ∀ v ∈ arguments, v.map Owner.depth ∈ roots)
    (check : mayRead (expand l (update l h i (afterCall kind (expand l h i) roots)) i)) :
    ∃ v, newValue = some v := by
  have bound := List.all_eq_true.mp check _ (call_covers l i exec input visible i)
  cases newValue with
  | none => simp at bound
  | some v => exact ⟨v, rfl⟩

theorem onPresence_covers (roots : List (Option Nat)) {v : Owner}
    (covered : some v.depth ∈ roots) :
    some v.depth ∈ onPresence roots ∧ mayRead (onPresence roots) = true := by
  constructor
  · simp [onPresence, covered]
  · exact List.all_eq_true.mpr fun _ member => (List.mem_filter.mp member).2

theorem stale_presence :
    Call .unknown (some outside) [] none ∧
    mayRead [some outside.depth] = true ∧
    mayRead (afterCall .unknown [some outside.depth] []) = false := by
  exact ⟨Call.reset, rfl, rfl⟩

theorem unknown_call_needs_both :
    let localRoot := [some inside.depth]
    let remote := [some outside.depth]
    mayStore 0 (afterCall .unknown localRoot remote) = false ∧
    mayStore 0 (afterCall .unknown remote localRoot) = false ∧
    mayStore 0 (afterCall .replace localRoot remote) = true ∧
    mayStore 0 (afterCall .clear localRoot localRoot) = true ∧
    mayRead (afterCall .unknown remote remote) = false := by decide

end Strict.OptionalRef
