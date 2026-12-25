-- SPDX-License-Identifier: Apache-2.0
import Strict.MovedRetirement
import Strict.Protocol
open Strict

private def initial : World := [Cell.owned 4]
private def steps (ops : List Op) : Cmd :=
  (ops.map (Cmd.step 0)).foldr .seq .skip

#guard validate (steps [.consume, .retire]) .strict initial
#guard validate (steps [.consume, .retire]) .verified initial
#guard !validate (steps [.consume, .close]) .strict initial
#guard !validate (steps [.consume, .retire, .read]) .strict initial
#guard !validate (steps [.consume, .retire, .store 1]) .strict initial
#guard !validate (steps [.consume, .retire, .acquire]) .strict initial
#guard !validate (steps [.consume, .retire, .retire]) .strict initial

-- Actual scope lifetime end is admissible on either originally live or
-- moved-from branch, but not when a modeled loan remains.
#guard validate (.seq (.fork (.step 0 .consume) .skip) (.step 0 .retire)) .strict initial
#guard !validate (steps [.share 7, .retire]) .strict initial
#guard validate (steps [.share 7, .endShare 7, .retire]) .strict initial

-- Ordinary lifetime end is not an explicit protocol close certificate.
#guard validate (steps [.acquire, .retire]) .strict [{}]
#guard !Protocol.checkClosed 0 (steps [.acquire, .retire]) {mode := .strict} [{}]
#guard Protocol.checkClosed 0 (steps [.acquire, .close]) {mode := .strict} [{}]
