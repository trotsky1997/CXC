-- SPDX-License-Identifier: Apache-2.0
import Strict.TransportDestinations
open Strict.Transport

private def emptyBounds : Bounds := fun _ => 0
private def choice : Payload := .choose .owned (.loan 2)
private def bundle : Payload := .bundle (.loan 0) (.loan 2)

-- One empty alternative is not sufficient for caller or ungranted task.
#guard allow (inspect emptyBounds .owned) .caller
#guard !allow (inspect emptyBounds choice) .caller
#guard !allow (inspect emptyBounds choice) (.task false)
#guard allow (inspect emptyBounds choice) (.task true)

-- Grant permission is task-specific; a too-shallow destination still
-- cannot hold the payload, and its caller return is still refused.
#guard !allow (inspect emptyBounds bundle) (.slot 1)
#guard allow (inspect emptyBounds bundle) (.slot 2)
#guard !allow (inspect emptyBounds bundle) .caller

private def branches : Program :=
  .branch (.save 0 false .owned) (.save 0 false (.loan 3))
#guard allow (analyze (.save 0 false .owned) emptyBounds 0) .caller
#guard !allow (analyze branches emptyBounds 0) .caller
#guard !allow (analyze branches emptyBounds 0) (.task false)
#guard allow (analyze branches emptyBounds 0) (.task true)
#guard !allow (analyze branches emptyBounds 0) (.slot 2)
#guard allow (analyze branches emptyBounds 0) (.slot 3)
#guard allow (analyze branches emptyBounds 1) .caller
