-- SPDX-License-Identifier: Apache-2.0
import Strict.OptionalRef

/-!
Composition of two already modeled reference-optional call effects.
The concrete second call receives the actual intermediate slot value;
the abstract second call receives the corresponding updated summary.
This is not a proof that C++ frontend analysis identifies the effects,
aliases, eligible roots, or all exceptional control-flow paths.
-/
namespace Strict.OptionalRef

def storeSlot (m : State) (i : Slot) (v : Option Owner) : State :=
  fun j => if j = i then v else m j

def summarizeCall (l : Layout) (h : Summary) (i : Slot)
    (effect : Effect) (roots : List (Option Nat)) : Summary :=
  update l h i (afterCall effect (expand l h i) roots)

theorem two_calls_cover (l : Layout) {m : State} {h : Summary}
    {i j : Slot} {first second : Effect}
    {args1 args2 : List (Option Owner)}
    {v1 v2 : Option Owner} {roots1 roots2 : List (Option Nat)}
    (input : Covers (expand l h) m)
    (call1 : Call first (m i) args1 v1)
    (visible1 : ∀ v ∈ args1, v.map Owner.depth ∈ roots1)
    (call2 : Call second (storeSlot m i v1 j) args2 v2)
    (visible2 : ∀ v ∈ args2, v.map Owner.depth ∈ roots2) :
    Covers (expand l (summarizeCall l (summarizeCall l h i first roots1) j second roots2))
      (storeSlot (storeSlot m i v1) j v2) := by
  have intermediate : Covers (expand l (summarizeCall l h i first roots1))
      (storeSlot m i v1) := by
    unfold summarizeCall storeSlot
    exact call_covers l i call1 input visible1
  exact call_covers l j call2 intermediate visible2

end Strict.OptionalRef
