-- SPDX-License-Identifier: Apache-2.0
import Strict.LoanInvalidation

open Strict

private def steps (ops : List Op) : Cmd :=
  (ops.map (Cmd.step 0)).foldr .seq .skip
private def initial : World := [Cell.owned 8]
private def shared : Cmd := steps [.share 4, .share 9]
private def chooseOne : Cmd := .fork (steps [.endShare 4]) (steps [.endShare 9])
private def chooseBoth : Cmd :=
  .fork (steps [.endShare 4, .endShare 9]) (steps [.endShare 9, .endShare 4])

#guard validate (.seq shared (steps [.endShare 4, .via 9])) .strict initial
#guard !validate (.seq shared (steps [.endShare 4, .via 4])) .strict initial
#guard !validate (.seq shared (steps [.endShare 4, .resize 1])) .strict initial
#guard !validate (.seq shared (steps [.endShare 9, .consume])) .strict initial
#guard !validate (.seq shared (.seq chooseOne (steps [.resize 1]))) .strict initial
#guard validate (.seq shared (.seq chooseBoth (steps [.resize 1, .read]))) .strict initial
#guard !validate (.seq shared (.seq chooseBoth (steps [.resize 1, .via 4]))) .strict initial
#guard validate (.seq shared (.seq chooseBoth (steps [.resize 1, .read]))) .verified initial
#guard !validate (.seq shared (.grant .pointer_deref (steps [.endShare 4, .resize 1]))) .strict initial
