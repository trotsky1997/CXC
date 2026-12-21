-- SPDX-License-Identifier: Apache-2.0
import Strict.Wire

open Strict Lean

def main (args : List String) : IO UInt32 := do
  let [path] := args | do
    IO.eprintln "usage: lake env lean --run Check.lean <queries.jsonl|->"
    return 2
  let text ← if path = "-" then (← IO.getStdin).readToEnd else IO.FS.readFile path
  let mut count := 0
  let mut rejected := false
  for line in text.splitOn "\n" do
    if line.trimAscii.isEmpty then continue
    count := count + 1
    match decode line with
    | .error why =>
      IO.eprintln s!"Malformed query {count}: {why}"
      return 2
    | .ok q =>
      let accepted := validate q.program q.mode q.initial
      IO.println (Json.mkObj [("accept", toJson accepted)]).compress
      if !accepted then rejected := true
  if count = 0 then
    IO.eprintln "Empty query stream"
    return 2
  return if rejected then 1 else 0
