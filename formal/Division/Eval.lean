-- SPDX-License-Identifier: Apache-2.0
import Division
open Division

def tag : Route → String
  | .trap => "trap"
  | .less => "less"
  | .one => "one"
  | .short => "short"
  | .narrow => "narrow"
  | .power => "power"
  | .chunks => "chunks"
  | .binary => "binary"

def showCosts (a b : Nat) : String :=
  s!"{tag (choose a b)} {oldCost a b} {cost a b}"

def query (line : String) : Option String := do
  let [kind, lhs, rhs] := line.splitOn " " | none
  if kind = "U" then
    let a ← lhs.toNat?
    let b ← rhs.toNat?
    guard (a < limit && b < limit)
    let some (q,r) := run a b | return "trap 0 0"
    return s!"{showCosts a b} {q} {r}"
  guard (kind = "S")
  let a ← lhs.toInt?
  let b ← rhs.toInt?
  guard (-(signBit : Int) ≤ a && a < (signBit : Int))
  guard (-(signBit : Int) ≤ b && b < (signBit : Int))
  let some (q,r) := signedRun a b | return "trap 0 0"
  return s!"{showCosts a.natAbs b.natAbs} {q} {r}"

def main : IO UInt32 := do
  let data ← (← IO.getStdin).readToEnd
  let mut count := 0
  for row in data.splitOn "\n" do
    if row.trimAscii.isEmpty then continue
    count := count + 1
    let some text := query row.trimAscii.toString | do
      IO.eprintln s!"Invalid input {count}"
      return 2
    IO.println text
  return if count = 0 then 2 else 0
