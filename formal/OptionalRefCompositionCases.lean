-- SPDX-License-Identifier: Apache-2.0
import Strict.OptionalRefComposition

open Strict.OptionalRef

private def separate : Layout where
  group := id
  whole := fun _ => true
  distinct := by
    intro i j _ same
    exact same

private def localRoots : List (Option Nat) := [some 1]
private def callerRoots : List (Option Nat) := [some 0]
private def afterFirst : Summary :=
  summarizeCall separate initial 0 .replace localRoots
private def afterUnknown : Summary :=
  summarizeCall separate afterFirst 0 .unknown callerRoots
private def afterReplacement : Summary :=
  summarizeCall separate afterFirst 0 .replace callerRoots

-- Stale entry facts would mistakenly permit a local referent after the
-- unknown second call preserves the first operation's state.
#guard mayStore 0 (expand separate
  (summarizeCall separate initial 0 .unknown callerRoots) 0)
#guard !mayStore 0 (expand separate afterUnknown 0)
#guard !mayRead (expand separate afterUnknown 0)

-- A known second replacement restores an eligible caller root.
#guard mayStore 0 (expand separate afterReplacement 0)
#guard mayRead (expand separate afterReplacement 0)

-- A write to one independently tracked wrapper must not alter another.
#guard !mayStore 0 (expand separate
  (summarizeCall separate afterFirst 1 .replace callerRoots) 0)
#guard mayStore 0 (expand separate
  (summarizeCall separate afterFirst 1 .replace callerRoots) 1)
