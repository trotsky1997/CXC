-- SPDX-License-Identifier: Apache-2.0
import Strict.EffectComposition

open Strict.Effects

-- Duplicate/overlapping root sets revoke exactly their union; an unrelated
-- root retains its tag and generation lease.
#guard (revoke [1,1] (revoke [0,1] checked) 0).tag == none
#guard (revoke [1,1] (revoke [0,1] checked) 1).lease == none
#guard (revoke [1,1] (revoke [0,1] checked) 2) == checked 2

private def normalOnly : Program :=
  .scope (.exit .normal) [1] true false
private def handled : Program :=
  .handle (.scope (.call [0] true) [1] true false) (.exit .normal)
private def throwingCleanup : Program :=
  .scope (.exit .returning) [0] false true

-- EH-only cleanup skips an ordinary exit, preserving the untouched lease.
#guard (analyze normalOnly checked).any (fun p => p.1 == .normal)
#guard permits (analyze normalOnly checked) .normal 1 (.lease 7)

-- On a caught exceptional alternative, the handler cannot rely on either
-- the call's written root or the cleanup's guarded root. The untouched
-- sibling survives both alternatives.
#guard (analyze handled checked).any (fun p => p.1 == .normal)
#guard !permits (analyze handled checked) .normal 0 (.tag true)
#guard !permits (analyze handled checked) .normal 1 (.lease 7)
#guard permits (analyze handled checked) .normal 2 (.lease 7)

-- A cleanup that may throw can preserve or replace a returning edge.
-- Ensure both alternatives exist rather than relying on vacuous permits.
#guard (analyze throwingCleanup checked).any (fun p => p.1 == .returning)
#guard (analyze throwingCleanup checked).any (fun p => p.1 == .raised)
#guard !permits (analyze throwingCleanup checked) .returning 0 (.tag true)
#guard !permits (analyze throwingCleanup checked) .raised 0 (.lease 7)
#guard permits (analyze throwingCleanup checked) .raised 2 (.lease 7)
