-- SPDX-License-Identifier: Apache-2.0
import Strict.MovementRestoration

open Strict Strict.Movement

private def initial : World := [Cell.owned 8, Cell.owned 13]
private def moved : Cmd := select .consume [0,1]
private def reversed : Cmd := select .consume [1,0]
private def restoreFirst : Cmd :=
  .seq (.step 0 (.store 3)) (.step 1 .read)
private def restoreSecond : Cmd :=
  .seq (.step 1 (.store 5)) (.step 0 .read)

#guard !validate (.seq moved restoreFirst) .strict initial
#guard !validate (.seq moved restoreSecond) .strict initial
#guard !validate (.seq reversed restoreFirst) .strict initial
#guard !validate (.seq reversed restoreSecond) .verified initial
#guard validate (.seq moved (restoreBoth 3 5)) .strict initial
#guard validate (.seq reversed (restoreBoth 3 5)) .verified initial

-- Candidate roots with a live loan or retired state do not become
-- acceptable merely by planning later reinitialization.
#guard !validate (.seq moved (restoreBoth 3 5)) .strict
  [{phase := .live, extent := 8, readers := [7]}, Cell.owned 13]
#guard !validate (.seq moved (restoreBoth 3 5)) .strict
  [Cell.owned 8, {phase := .retired}]
