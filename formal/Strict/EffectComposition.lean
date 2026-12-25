-- SPDX-License-Identifier: Apache-2.0
import Strict.Effects

/-!
Compositional frame summaries for sequential modeled effects. The caller
must already know that each write set covers all concrete changes.
This neither extracts real C++ effects nor proves exception completeness.
-/
namespace Strict.Effects

theorem frame_compose {before middle after : Heap}
    {first second : List Root}
    (a : Frame first before middle)
    (b : Frame second middle after) :
    Frame (first ++ second) before after := by
  intro r absent
  have notFirst : r ∉ first := fun member =>
    absent (List.mem_append_left _ member)
  have notSecond : r ∉ second := fun member =>
    absent (List.mem_append_right _ member)
  exact (b r notSecond).trans (a r notFirst)

theorem revoke_compose (first second : List Root) (s : Facts) :
    revoke second (revoke first s) = revoke (first ++ second) s := by
  funext r
  by_cases a : r ∈ first <;> by_cases b : r ∈ second <;>
    simp [revoke, List.mem_append, a, b]

theorem sequential_frame_valid {before middle after : Heap}
    {s : Facts} {first second : List Root}
    (start : Valid before s)
    (a : Frame first before middle)
    (b : Frame second middle after) :
    Valid after (revoke (first ++ second) s) :=
  revoke_valid start (frame_compose a b)

end Strict.Effects
