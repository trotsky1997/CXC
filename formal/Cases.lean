-- SPDX-License-Identifier: Apache-2.0
import Strict.Fixtures
import Strict.Wire

open Lean Strict Strict.Fixtures

def main : IO Unit := do
  for s in samples do
    let code ← match s.source with
      | .ok text => pure text
      | .error why => throw (IO.userError (s.name ++ ": " ++ why))
    unless s.accepted = s.code.isEmpty do
      throw (IO.userError ("unexpected model decision for " ++ s.name))
    let row := Json.mkObj [
      ("name", toJson s.name), ("accept", toJson s.accepted),
      ("mode", toJson (if s.mode = .verified then "verified" else "strict")),
      ("portable", toJson s.kind.portable), ("code", toJson s.code),
      ("query", toJson (Query.mk s.mode s.kind.input s.program)),
      ("grants", toJson (grants s.program)), ("source", toJson code)]
    IO.println row.compress
