-- SPDX-License-Identifier: Apache-2.0
import Strict.Fixtures
import Strict.MovementCases

open Lean Strict Strict.Fixtures

private def printCase (name : String) (q : Query) (expected code : String) (portable : Bool) :
    IO Unit := do
  let accepted := validate q.program q.mode q.initial
  unless accepted = expected.isEmpty do
    throw (IO.userError ("unexpected model decision for " ++ name))
  let row := Json.mkObj [
    ("name", toJson name), ("accept", toJson accepted), ("mode", toJson q.mode),
    ("portable", toJson portable), ("code", toJson expected), ("query", toJson q),
    ("grants", toJson (grants q.program)), ("source", toJson code)]
  IO.println row.compress

def main : IO Unit := do
  for s in samples do
    let code ← match s.source with
      | .ok text => pure text
      | .error why => throw (IO.userError (s.name ++ ": " ++ why))
    printCase s.name ⟨s.mode, s.kind.input, s.program⟩ s.code code s.kind.portable
  for t in MovementCases.tests do
    printCase t.name t.query t.expected t.source false
