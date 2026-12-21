-- SPDX-License-Identifier: Apache-2.0
import Strict.Validator
import Lean.Data.Json

/-! Unverified interchange for replaying typed tests. Unknown fields,
noncanonical constructors and missing fields are rejected on round-trip. -/
namespace Strict
open Lean

deriving instance ToJson, FromJson for Span, Numeric, Mode, Cap, Phase, Cell, Op, Cmd

structure Query where
  mode : Mode
  initial : World
  program : Cmd
  deriving ToJson, FromJson

def decode (line : String) : Except String Query := do
  let json ← Json.parse line
  let q : Query ← fromJson? json
  unless json == toJson q do throw "expected a canonical Strict query"
  return q

end Strict
